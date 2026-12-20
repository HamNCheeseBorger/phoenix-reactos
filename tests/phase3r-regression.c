/* SPDX-License-Identifier: GPL-2.0-or-later
 * Native AMD64 bounded read-only power-base API, actual FADT evidence.
 * Isolated guest only: privilege changes are to this fixture's token. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <powrprof.h>
typedef LONG (WINAPI *INFO)(ULONG,PVOID,ULONG,PVOID,ULONG);
typedef ULONG (WINAPI *ROLE)(ULONG);
typedef ULONG (WINAPI *OLDROLE)(void);
typedef BOOL (WINAPI *CAPS)(SYSTEM_POWER_CAPABILITIES*);
typedef struct { ULONG Version,Flags; union { LPWSTR Simple; struct { HMODULE Module;ULONG Id,Count;LPWSTR *Strings; } Detailed; } Reason; } REASON;
typedef HANDLE (WINAPI *CREATE)(REASON*);
typedef BOOL (WINAPI *CHANGE)(HANDLE,ULONG);
static FILE *out;static unsigned pass,fail;
#define CHECK(label,expr) do { int check_ok=!!(expr);fprintf(out,"%s %s\n",check_ok?"PASS":"FAIL",label);if(check_ok)++pass;else ++fail;fflush(out); } while(0)
#define FP(m,t,n) ((t)(void*)GetProcAddress(m,n))
#define NOT_IMPL ((LONG)0xc0000002)
#define BAD_PARAM ((LONG)0xc000000d)
#define BAD_ADDR ((LONG)0xc0000005)
#define SHORT ((LONG)0xc0000023)
#define NOT_SUPPORTED ((LONG)0xc00000bb)
#define PROFILE 0x50485805
#define QUERY_OBJECT 0x50485803
#define EXEC 16
#define CAP 4
#define BAT 5
#define VALID(h) ((h)!=NULL&&(h)!=INVALID_HANDLE_VALUE)
static INFO call,native;
static ROLE role;
static BOOL exec_eq(ULONG expected)
{
    ULONG a=~0U,b=~0U;
    return call(EXEC,NULL,0,&a,4)==0&&native(EXEC,NULL,0,&b,4)==0&&a==expected&&b==expected;
}
/* Independently walk the boot ACPI driver's volatile table publication.
 * The production query does NOT read this registry or any fixture data. */
static BOOL read_fadt(HKEY key,unsigned depth,BYTE *data,DWORD *len)
{
    DWORD type=0,size=*len,i;
    if(RegQueryValueExW(key,L"00000000",NULL,&type,data,&size)==ERROR_SUCCESS&&type==REG_BINARY&&size>=46&&!memcmp(data,"FACP",4)){*len=size;return TRUE;}
    if(!depth)return FALSE;
    for(i=0;i<32;++i){
        WCHAR name[128];DWORD n=128;HKEY child;
        LONG e=RegEnumKeyExW(key,i,name,&n,NULL,NULL,NULL,NULL);
        if(e==ERROR_NO_MORE_ITEMS)break;
        if(!e&&RegOpenKeyExW(key,name,0,KEY_READ,&child)==0){
            BOOL found=read_fadt(child,depth-1,data,len);RegCloseKey(child);
            if(found)return TRUE;
        }
    }
    return FALSE;
}
static BOOL read_attrs(HANDLE token,LUID id,DWORD *attrs)
{
    BYTE data[2048];DWORD len,i;TOKEN_PRIVILEGES *p=(TOKEN_PRIVILEGES*)data;
    if(!GetTokenInformation(token,TokenPrivileges,data,sizeof(data),&len))return FALSE;
    *attrs=0xffffffff;
    for(i=0;i<p->PrivilegeCount;++i)
        if(p->Privileges[i].Luid.LowPart==id.LowPart&&p->Privileges[i].Luid.HighPart==id.HighPart){*attrs=p->Privileges[i].Attributes;break;}
    return TRUE;
}
static BOOL disabled(DWORD attr){return attr==0xffffffff||!(attr&SE_PRIVILEGE_ENABLED);}
static void privilege_checks(ULONG expected_role)
{
    HANDLE token=NULL,restricted=NULL,threadtoken=NULL;LUID shut={0},page={0};
    TOKEN_PRIVILEGES tp;DWORD bs=0,bp=0,as=0,ap=0,rs=0,rp=0;ULONG flags=0;BOOL ok;
    CHECK("lookup shutdown privilege",LookupPrivilegeValueW(NULL,L"SeShutdownPrivilege",&shut));
    CHECK("lookup create pagefile privilege",LookupPrivilegeValueW(NULL,L"SeCreatePagefilePrivilege",&page));
    CHECK("open own process token",OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY|TOKEN_ADJUST_PRIVILEGES|TOKEN_DUPLICATE,&token));
    if(!token)return;
    tp.PrivilegeCount=1;tp.Privileges[0].Luid=shut;tp.Privileges[0].Attributes=0;
    CHECK("disable fixture shutdown privilege",AdjustTokenPrivileges(token,FALSE,&tp,0,NULL,NULL));
    tp.Privileges[0].Luid=page;tp.Privileges[0].Attributes=0;
    CHECK("disable fixture pagefile privilege",AdjustTokenPrivileges(token,FALSE,&tp,0,NULL,NULL));
    CHECK("read disabled fixture token privileges",read_attrs(token,shut,&bs)&&read_attrs(token,page,&bp)&&disabled(bs)&&disabled(bp));
    fprintf(out,"INFO process before shutdown=%08lx pagefile=%08lx\n",(unsigned long)bs,(unsigned long)bp);
    CHECK("read execution state without enabling privileges",call(EXEC,NULL,0,&flags,4)==0);
    CHECK("unsupported policy write does not succeed",call(0,&flags,4,NULL,0)==NOT_IMPL);
    CHECK("unsupported hibernation change does not succeed",call(10,&flags,4,NULL,0)==NOT_IMPL);
    CHECK("role unchanged with disabled process privileges",role(2)==expected_role);
    CHECK("token privilege attributes exactly unchanged",read_attrs(token,shut,&as)&&read_attrs(token,page,&ap)&&as==bs&&ap==bp);
    fprintf(out,"INFO process after shutdown=%08lx pagefile=%08lx\n",(unsigned long)as,(unsigned long)ap);
    ok=CreateRestrictedToken(token,DISABLE_MAX_PRIVILEGE,0,NULL,0,NULL,0,NULL,&restricted);
    CHECK("create real restricted token",ok&&restricted);
    if(ok&&restricted){
        CHECK("restricted token power privileges disabled",read_attrs(restricted,shut,&rs)&&read_attrs(restricted,page,&rp)&&disabled(rs)&&disabled(rp));
        ok=ImpersonateLoggedOnUser(restricted);CHECK("impersonate restricted token",ok);
        if(ok){
            CHECK("open real impersonation token",OpenThreadToken(GetCurrentThread(),TOKEN_QUERY,TRUE,&threadtoken));
            if(threadtoken){
                CHECK("thread power privileges disabled",read_attrs(threadtoken,shut,&rs)&&read_attrs(threadtoken,page,&rp)&&disabled(rs)&&disabled(rp));
                flags=~0U;CHECK("restricted read permitted",call(EXEC,NULL,0,&flags,4)==0);
                CHECK("restricted platform role matches",role(2)==expected_role);
                CHECK("restricted policy write rejected",call(0,&flags,4,NULL,0)==NOT_IMPL);
                CHECK("thread token privileges unchanged",read_attrs(threadtoken,shut,&as)&&read_attrs(threadtoken,page,&ap)&&as==rs&&ap==rp);
                CloseHandle(threadtoken);
            }
            CHECK("revert restricted impersonation",RevertToSelf());
        }
        CloseHandle(restricted);
    }
    /* Shutdown/pagefile disablement is confined to the exiting fixture process.
     * No restoration to a more privileged state is necessary. */
    CloseHandle(token);
}
int main(int argc,char **argv)
{
    HMODULE p,alias,other,k,n,stat,fw;OLDROLE oldrole;CAPS getcaps;
    CREATE create;CHANGE set,clear;REASON reason={0};HANDLE request;
    SYSTEM_POWER_CAPABILITIES c1,c2,c3;
    SYSTEM_BATTERY_STATE b1={0},b2={0};SYSTEM_POWER_STATUS status;
    BYTE fadt[4096],buf[256],*pages;DWORD len=sizeof(fadt),i,old;
    HKEY key=NULL;ULONG raw=~0U,expect=0,role2,flags=~0U,base=~0U;
    LONG rc;BOOL found=FALSE,valid=FALSE;unsigned char sum=0;
    SYSTEM_INFO si;
    out=fopen(argc>1?argv[1]:"A:\\PHX3R.TXT","w");if(!out)return 2;
    CHECK("native AMD64 process",sizeof(void*)==8);
    CHECK("set poison shadow directory",SetCurrentDirectoryW(L"A:\\shadow"));
    alias=LoadLibraryW(L"API-MS-WIN-POWER-BASE-L1-1-0.DLL");p=LoadLibraryW(L"powrprof.dll");
    CHECK("exact alias resolves to powrprof",alias&&alias==p);
    CHECK("poison shadow bypassed",alias&&!GetProcAddress(alias,"PoisonMarker"));
    other=LoadLibraryW(L"api-ms-win-power-base-l1-1-9.dll");
    CHECK("unknown adjacent contract not guessed",!other);if(other)FreeLibrary(other);
    SetCurrentDirectoryW(L"A:\\");
    n=GetModuleHandleW(L"ntdll.dll");k=GetModuleHandleW(L"kernel32.dll");
    call=FP(alias,INFO,"CallNtPowerInformation");native=FP(n,INFO,"NtPowerInformation");
    role=FP(alias,ROLE,"PowerDeterminePlatformRoleEx");oldrole=FP(p,OLDROLE,"PowerDeterminePlatformRole");getcaps=FP(p,CAPS,"GetPwrCapabilities");
    create=FP(k,CREATE,"PowerCreateRequest");set=FP(k,CHANGE,"PowerSetRequest");clear=FP(k,CHANGE,"PowerClearRequest");
    CHECK("all API and native functions resolve",call&&native&&role&&oldrole&&getcaps&&create&&set&&clear);
    if(!call||!native||!role||!oldrole||!getcaps||!create||!set||!clear)goto done;
    CHECK("open volatile hardware FADT registry",RegOpenKeyExW(HKEY_LOCAL_MACHINE,L"HARDWARE\\ACPI\\FADT",0,KEY_READ,&key)==0);
    if(key){found=read_fadt(key,3,fadt,&len);RegCloseKey(key);}
    CHECK("extract independently published real FADT",found);
    if(found){
        ULONG declared=(ULONG)fadt[4]|((ULONG)fadt[5]<<8)|((ULONG)fadt[6]<<16)|((ULONG)fadt[7]<<24);
        if(declared>=46&&declared<=len){for(i=0;i<declared;++i)sum=(unsigned char)(sum+fadt[i]);valid=fadt[8]>=2&&sum==0;}
        if(valid)expect=fadt[45]<=8?fadt[45]:0;
        fprintf(out,"INFO firmware table length=%lu revision=%u byte45=%u checksum=%u valid_profile=%d\n",(unsigned long)declared,fadt[8],fadt[45],sum,valid);
        rc=native(PROFILE,NULL,0,&raw,4);
        CHECK("private kernel HAL profile matches independently read table",valid?(rc==0&&raw==expect):(rc==NOT_SUPPORTED&&raw==~0U));
    }
    /* Establish the expected public role independently of the HAL query.
     * The ACPI 1.0 test guest has no preferred profile. A successful
     * battery query is required before interpreting the absence of a battery. */
    rc=native(BAT,NULL,0,&b1,sizeof(b1));
    CHECK("native battery state query succeeds",rc==0);
    if(!expect && rc==0)
        expect=b1.BatteryPresent ? PlatformRoleMobile : PlatformRoleDesktop;
    role2=role(2);
    fprintf(out,"INFO role V2=%lu expected=%lu battery=%u\n",
            (unsigned long)role2,(unsigned long)expect,(unsigned)b1.BatteryPresent);
    CHECK("V2 role agrees with firmware or native battery state",role2==expect);
    CHECK("V1 maps slate to mobile and preserves other roles",
          role(1)==(expect==PlatformRoleSlate?PlatformRoleMobile:expect));
    CHECK("legacy role matches V1",oldrole()==role(1));
    CHECK("invalid role versions unspecified",role(0)==0&&role(3)==0&&role(~0U)==0);
    raw=~0U;CHECK("private native profile rejects input",native(PROFILE,&raw,4,&flags,4)==BAD_PARAM);
    CHECK("private native profile rejects short output",native(PROFILE,NULL,0,&raw,3)==SHORT&&raw==~0U);
    CHECK("private native profile unavailable through public wrapper",call(PROFILE,NULL,0,&raw,4)==NOT_IMPL&&raw==~0U);
    memset(&c1,0xaa,sizeof(c1));memset(&c2,0xbb,sizeof(c2));memset(&c3,0xcc,sizeof(c3));
    CHECK("native capabilities query succeeds",native(CAP,NULL,0,&c1,sizeof(c1))==0);
    CHECK("modern power-base capabilities success",call(CAP,NULL,0,&c2,sizeof(c2))==0);
    CHECK("capabilities bytes equal native data",!memcmp(&c1,&c2,sizeof(c1)));
    CHECK("legacy GetPwrCapabilities agrees",getcaps(&c3)&&!memcmp(&c1,&c3,sizeof(c1)));
    fprintf(out,"INFO caps S5=%d S1=%d S2=%d S3=%d S4=%d battery=%d\n",c1.SystemS5,c1.SystemS1,c1.SystemS2,c1.SystemS3,c1.SystemS4,c1.SystemBatteriesPresent);
    CHECK("guest ACPI shutdown capability recorded",c1.SystemS5);
    CHECK("public battery state query succeeds",call(BAT,NULL,0,&b2,sizeof(b2))==0);
    CHECK("battery state matches native snapshot",!memcmp(&b1,&b2,sizeof(b1)));
    CHECK("battery-less guest reports no battery",!c1.SystemBatteriesPresent&&!b1.BatteryPresent);
    CHECK("legacy system power status battery agrees",GetSystemPowerStatus(&status)&&(status.BatteryFlag&128));
    memset(buf,0x7b,sizeof(buf));
    CHECK("oversized output uses only defined capability span",call(CAP,NULL,0,buf,sizeof(buf))==0&&!memcmp(buf,&c1,sizeof(c1))&&buf[sizeof(c1)]==0x7b&&buf[sizeof(buf)-1]==0x7b);
    memset(buf,0x7b,sizeof(buf));
    CHECK("capabilities rejects short buffer",call(CAP,NULL,0,buf,sizeof(c1)-1)==SHORT&&buf[0]==0x7b);
    CHECK("battery rejects nonnull input even zero length",call(BAT,buf,0,&b2,sizeof(b2))==BAD_PARAM);
    CHECK("execution state rejects null input with nonzero length",call(EXEC,NULL,4,&flags,4)==BAD_PARAM&&flags==~0U);
    CHECK("null output with adequate length rejected",call(EXEC,NULL,0,NULL,4)==BAD_ADDR);
    CHECK("null and zero output too small",call(CAP,NULL,0,NULL,0)==SHORT);
    CHECK("unimplemented idle query explicitly fails",call(12,NULL,0,buf,sizeof(buf))==NOT_IMPL&&buf[0]==0x7b);
    CHECK("unbacked processor limits explicitly fail",call(11,NULL,0,buf,sizeof(buf))==NOT_IMPL&&buf[0]==0x7b);
    CHECK("private request object transport blocked at public API",call(QUERY_OBJECT,NULL,0,buf,sizeof(buf))==NOT_IMPL&&buf[0]==0x7b);
    CHECK("unknown information class explicitly fails",call(~0U,NULL,0,buf,sizeof(buf))==NOT_IMPL);
    GetSystemInfo(&si);pages=VirtualAlloc(NULL,si.dwPageSize*2,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
    CHECK("allocate protected output span fixture",pages!=NULL);
    if(pages){
        CHECK("make second page noaccess",VirtualProtect(pages+si.dwPageSize,si.dwPageSize,PAGE_NOACCESS,&old));
        pages[si.dwPageSize-1]=0x5e;
        CHECK("noaccess output rejected",call(CAP,NULL,0,pages+si.dwPageSize,sizeof(c1))==BAD_ADDR);
        CHECK("cross page output rejected without write",call(EXEC,NULL,0,pages+si.dwPageSize-1,4)==BAD_ADDR&&pages[si.dwPageSize-1]==0x5e);
        CHECK("make second page readonly",VirtualProtect(pages+si.dwPageSize,si.dwPageSize,PAGE_READONLY,&old));
        CHECK("readonly output rejected",call(BAT,NULL,0,pages+si.dwPageSize,sizeof(b2))==BAD_ADDR);
        CHECK("uncommitted/wrapping address rejected",call(EXEC,NULL,0,(void*)(ULONG_PTR)-2,4)==BAD_ADDR);
        CHECK("free test span",VirtualFree(pages,0,MEM_RELEASE));
    }
    CHECK("initial execution state known",native(EXEC,NULL,0,&base,4)==0);
    CHECK("initial public state equals native",exec_eq(base));
    reason.Flags=1;reason.Reason.Simple=L"Phase 3R counted native request";request=create(&reason);
    CHECK("create native power request",VALID(request));
    if(VALID(request)){
        CHECK("set display request",set(request,0));
        CHECK("actual native display bit exposed through alias",exec_eq(base|2));
        CHECK("set system request",set(request,1));
        CHECK("actual combined bits exposed through alias",exec_eq(base|3));
        CHECK("clear display request",clear(request,0));
        CHECK("remaining native system bit",exec_eq(base|1));
        CHECK("close final handle releases request",CloseHandle(request));
        CHECK("actual aggregate returns to initial",exec_eq(base));
    }
    privilege_checks(expect);
    stat=LoadLibraryW(L"A:\\PHXSTAT.DLL");CHECK("static power-base fixture loads",stat!=NULL);
    if(stat){BOOL(WINAPI *f)(ULONG,ULONG)=(void*)GetProcAddress(stat,"RunStatic");CHECK("static alias executes actual role and power state",f&&f(expect,base));FreeLibrary(stat);}
    fw=LoadLibraryW(L"A:\\PHXFW.DLL");CHECK("forwarded power-base fixture loads",fw!=NULL);
    if(fw){INFO f=FP(fw,INFO,"ForwardPower");flags=~0U;CHECK("forwarder reaches identical public query",f&&f==call&&f(EXEC,NULL,0,&flags,4)==0&&flags==base);FreeLibrary(fw);}
done:
    fprintf(out,"SUMMARY pass=%u fail=%u\nCOMPLETE\n",pass,fail);fclose(out);return fail?1:0;
}
