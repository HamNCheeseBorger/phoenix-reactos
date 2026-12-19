/* SPDX-License-Identifier: GPL-2.0-or-later
 * Native AMD64 registry-backed power scheme reads in a disposable LiveCD. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <powrprof.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
typedef DWORD (WINAPI *ACTIVE)(HKEY,GUID**);
typedef DWORD (WINAPI *READ)(HKEY,const GUID*,const GUID*,const GUID*,PULONG,PUCHAR,LPDWORD);
typedef DWORD (WINAPI *INDEX)(HKEY,const GUID*,const GUID*,const GUID*,LPDWORD);
typedef DWORD (WINAPI *WRITE)(HKEY,const GUID*,const GUID*,const GUID*,DWORD);
typedef DWORD (WINAPI *SET)(HKEY,GUID*);
static const GUID VG={0x7516b95f,0xf776,0x4464,{0x8c,0x53,0x06,0x16,0x7f,0x40,0xcc,0x99}};
static const GUID VI={0x3c0bc021,0xc8a8,0x4e07,{0xa9,0x73,0x6b,0x14,0xcb,0xcb,0x2b,0x7e}};
static const GUID DG={0x0012ee47,0x9041,0x4b5d,{0x9b,0x77,0x53,0x5f,0xba,0x8b,0x14,0x42}};
static const GUID DI={0x6738e2c4,0xe8a5,0x4a42,{0xb1,0x6a,0xe0,0x40,0xe7,0x69,0x75,0x6e}};
static const GUID SG={0x238c9fa8,0x0aad,0x41ed,{0x83,0xf4,0x97,0xbe,0x24,0x2c,0x8f,0x20}};
static const GUID SI={0x29f6c1db,0x86da,0x48c5,{0x9f,0xdb,0xf2,0xb6,0x7b,0x1f,0x44,0xda}};
static const GUID Foreign={0x381b4222,0xf694,0x41f0,{0x96,0x85,0xff,0x5b,0xb2,0x60,0xdf,0x2e}};
static const WCHAR Config[]=L"Control Panel\\PowerCfg";
static const WCHAR ActiveValue[]=L"CurrentPowerPolicy";
static const WCHAR KeyA[]=L"PowerPolicies\\9301",KeyB[]=L"PowerPolicies\\9302";
static FILE *out;
static unsigned pass,fail;
#define CHECK(label,expr) do { int check_ok=!!(expr);fprintf(out,"%s %s\n",check_ok?"PASS":"FAIL",label);if(check_ok)++pass;else ++fail;fflush(out); } while(0)
static BOOL same(const GUID *a,const GUID *b){return a&&b&&!memcmp(a,b,sizeof(*a));}
static BOOL value(READ f,const GUID *scheme,const GUID *group,const GUID *setting,DWORD expect)
{
    DWORD d=0xfeedbeef,sz=sizeof(d),type=0;
    return f(NULL,scheme,group,setting,&type,(PUCHAR)&d,&sz)==0&&d==expect&&type==REG_DWORD&&sz==4;
}
static BOOL set_active(HKEY root,const WCHAR *id,BOOL terminator)
{
    return RegSetValueExW(root,ActiveValue,0,REG_SZ,(const BYTE*)id,(lstrlenW(id)+(terminator?1:0))*sizeof(WCHAR))==0;
}
static BOOL store_policy(HKEY key,const USER_POWER_POLICY *p,DWORD type,DWORD size)
{
    return RegSetValueExW(key,L"Policies",0,type,(BYTE*)p,size)==0;
}
static void make_policy(USER_POWER_POLICY *p,DWORD k)
{
    ZeroMemory(p,sizeof(*p));p->Revision=1;
    p->VideoTimeoutAc=k+1;p->VideoTimeoutDc=k+2;
    p->SpindownTimeoutAc=k+3;p->SpindownTimeoutDc=k+4;
    p->IdleTimeoutAc=k+5;p->IdleTimeoutDc=k+6;
    p->IdleAc.Action=PowerActionSleep;p->IdleDc.Action=PowerActionSleep;
}
static void default_policy(HKEY root,ACTIVE active,READ ac,READ dc)
{
    WCHAR initial[16]={0},path[64];
    DWORD type=0,sz=sizeof(initial);
    GUID *g=NULL,*g2=NULL;USER_POWER_POLICY p;HKEY key;
    BOOL ok=RegQueryValueExW(root,ActiveValue,NULL,&type,(BYTE*)initial,&sz)==0&&type==REG_SZ&&sz<sizeof(initial);
    CHECK("actual default active ID exists in native profile",ok);
    CHECK("modern active query reads actual native default",active(NULL,&g)==0&&g!=NULL);
    CHECK("second active GUID allocation distinct but equal",active(NULL,&g2)==0&&g2&&g2!=g&&same(g,g2));
    if(ok&&g){
        _snwprintf(path,64,L"PowerPolicies\\%ls",initial);
        ok=RegOpenKeyExW(root,path,0,KEY_QUERY_VALUE,&key)==0;
        CHECK("actual active native policy key exists",ok);
        if(ok){
            sz=sizeof(p);type=0;
            ok=RegQueryValueExW(key,L"Policies",NULL,&type,(BYTE*)&p,&sz)==0&&type==REG_BINARY&&sz==sizeof(p)&&p.Revision==1;
            CHECK("native active policy correct binary layout",ok);
            if(ok){
                fprintf(out,"INFO default active video AC=%lu DC=%lu disk AC=%lu DC=%lu\n",p.VideoTimeoutAc,p.VideoTimeoutDc,p.SpindownTimeoutAc,p.SpindownTimeoutDc);
                CHECK("default AC display timeout equals actual registry",value(ac,g,&VG,&VI,p.VideoTimeoutAc));
                CHECK("default DC display timeout equals actual registry",value(dc,g,&VG,&VI,p.VideoTimeoutDc));
                CHECK("default AC disk timeout equals actual registry",value(ac,g,&DG,&DI,p.SpindownTimeoutAc));
                CHECK("default DC disk timeout equals actual registry",value(dc,g,&DG,&DI,p.SpindownTimeoutDc));
            }
            RegCloseKey(key);
        }
    }
    if(g)CHECK("active GUID owned by caller LocalFree",LocalFree(g)==NULL);
    if(g2)LocalFree(g2);
}
int main(int argc,char **argv)
{
    HMODULE mod,host,stat,fw,other;
    ACTIVE active;READ ac,dc;INDEX ai,di;WRITE wa,wd;SET set;
    HKEY root=NULL,a=NULL,b=NULL;DWORD disp,origtype,origsize=256,d,sz,type,err;
    BYTE orig[256],buf[16],*noaccess=NULL;GUID *g=NULL,*g2=NULL,*g3=NULL,*badout=NULL,unknown;USER_POWER_POLICY p,q;
    BOOL changed=FALSE,createda=FALSE,createdb=FALSE;
    out=fopen(argc>1?argv[1]:"A:\\PHX3P.TXT","w");if(!out)return 2;
    CHECK("native AMD64 process",sizeof(void*)==8);
    CHECK("set current directory to synthetic shadow",SetCurrentDirectoryW(L"A:\\shadow"));
    mod=LoadLibraryW(L"API-MS-WIN-POWER-SETTING-L1-1-0.DLL");host=LoadLibraryW(L"powrprof.dll");
    CHECK("exact alias resolves to real powrprof",mod&&mod==host);
    CHECK("curated alias bypasses poison",mod&&!GetProcAddress(mod,"PoisonMarker"));
    other=LoadLibraryW(L"api-ms-win-power-setting-l9-9-9.dll");
    CHECK("unmapped adjacent contract not guessed",!other);if(other)FreeLibrary(other);
    SetCurrentDirectoryW(L"A:\\");
    if(!mod||!host)goto done;
    active=(ACTIVE)GetProcAddress(mod,"PowerGetActiveScheme");ac=(READ)GetProcAddress(mod,"PowerReadACValue");dc=(READ)GetProcAddress(mod,"PowerReadDCValue");
    ai=(INDEX)GetProcAddress(mod,"PowerReadACValueIndex");di=(INDEX)GetProcAddress(mod,"PowerReadDCValueIndex");
    wa=(WRITE)GetProcAddress(host,"PowerWriteACValueIndex");wd=(WRITE)GetProcAddress(host,"PowerWriteDCValueIndex");set=(SET)GetProcAddress(host,"PowerSetActiveScheme");
    CHECK("all eight power functions resolve",active&&ac&&dc&&ai&&di&&wa&&wd&&set);
    if(!active||!ac||!dc||!ai||!di||!wa||!wd||!set)goto done;
    CHECK("active rejects null output",active(NULL,NULL)==ERROR_INVALID_PARAMETER);
    CHECK("reserved root rejected",active(HKEY_CURRENT_USER,&g)==ERROR_INVALID_PARAMETER);
    CHECK("open native current-user profile",RegOpenKeyExW(HKEY_CURRENT_USER,Config,0,KEY_READ|KEY_WRITE,&root)==0);
    if(!root)goto done;
    default_policy(root,active,ac,dc);
    err=RegQueryValueExW(root,ActiveValue,NULL,&origtype,orig,&origsize);
    CHECK("save original active registry data",err==0);
    if(err||!origsize||origsize>sizeof(orig))goto done;
    err=RegCreateKeyExW(root,KeyA,0,NULL,0,KEY_READ|KEY_WRITE,NULL,&a,&disp);
    createda=err==0&&disp==REG_CREATED_NEW_KEY;
    CHECK("create isolated policy A (never overwrite existing)",createda);if(!createda)goto done;
    err=RegCreateKeyExW(root,KeyB,0,NULL,0,KEY_READ|KEY_WRITE,NULL,&b,&disp);
    createdb=err==0&&disp==REG_CREATED_NEW_KEY;
    CHECK("create isolated policy B (never overwrite existing)",createdb);if(!createdb)goto done;
    make_policy(&p,100);make_policy(&q,200);
    CHECK("write native policy A with different AC and DC values",store_policy(a,&p,REG_BINARY,sizeof(p)));
    CHECK("write independent native policy B",store_policy(b,&q,REG_BINARY,sizeof(q)));
    changed=set_active(root,L"9301",TRUE);CHECK("select policy A in native registry",changed);if(!changed)goto done;
    CHECK("active scheme A discovered without default hardcoding",active(NULL,&g)==0&&g);
    if(!g)goto done;
    CHECK("stable independent allocation",active(NULL,&g2)==0&&g2&&g2!=g&&same(g,g2));if(g2){LocalFree(g2);g2=NULL;}
    CHECK("A video AC",value(ac,g,&VG,&VI,101));CHECK("A video DC",value(dc,g,&VG,&VI,102));
    CHECK("A disk AC",value(ac,g,&DG,&DI,103));CHECK("A disk DC",value(dc,g,&DG,&DI,104));
    CHECK("A sleep AC",value(ac,g,&SG,&SI,105));CHECK("A sleep DC",value(dc,g,&SG,&SI,106));
    CHECK("AC index uses actual policy",ai(NULL,g,&VG,&VI,&d)==0&&d==101);
    CHECK("DC index uses actual policy",di(NULL,g,&DG,&DI,&d)==0&&d==104);
    CHECK("null index output rejected",ai(NULL,g,&VG,&VI,NULL)==ERROR_INVALID_PARAMETER);
    type=0;sz=0;
    CHECK("size query returns required DWORD and type",ac(NULL,g,&VG,&VI,&type,NULL,&sz)==0&&type==REG_DWORD&&sz==4);
    memset(buf,0xa5,sizeof(buf));sz=3;type=0;
    CHECK("small buffer reports required size and preserves bytes",dc(NULL,g,&VG,&VI,&type,buf,&sz)==ERROR_MORE_DATA&&sz==4&&type==REG_DWORD&&buf[0]==0xa5&&buf[3]==0xa5);
    sz=sizeof(buf);
    CHECK("oversized buffer writes only four bytes",ac(NULL,g,&VG,&VI,NULL,buf,&sz)==0&&sz==4&&buf[0]==101&&buf[4]==0xa5);
    type=0;CHECK("type-only query",ac(NULL,g,&VG,&VI,&type,NULL,NULL)==0&&type==REG_DWORD);
    CHECK("non-null buffer with null size rejected",dc(NULL,g,&VG,&VI,NULL,buf,NULL)==ERROR_INVALID_PARAMETER);
    sz=sizeof(d);d=0xabcdef01;type=0x9876;
    CHECK("foreign Windows GUID not relabeled",ac(NULL,&Foreign,&VG,&VI,&type,(BYTE*)&d,&sz)==ERROR_FILE_NOT_FOUND&&d==0xabcdef01&&type==0x9876);
    CHECK("wrong subgroup-setting pair rejected",ac(NULL,g,&VG,&DI,NULL,(BYTE*)&d,&sz)==ERROR_FILE_NOT_FOUND);
    CHECK("null scheme rejected",ac(NULL,NULL,&VG,&VI,NULL,(BYTE*)&d,&sz)==ERROR_INVALID_PARAMETER);
    CHECK("null subgroup rejected",ac(NULL,g,NULL,&VI,NULL,(BYTE*)&d,&sz)==ERROR_INVALID_PARAMETER);
    CHECK("null setting rejected",ac(NULL,g,&VG,NULL,NULL,(BYTE*)&d,&sz)==ERROR_INVALID_PARAMETER);
    CHECK("reserved root rejected for read",ac(HKEY_CURRENT_USER,g,&VG,&VI,NULL,(BYTE*)&d,&sz)==ERROR_INVALID_PARAMETER);
    noaccess=VirtualAlloc(NULL,4096,MEM_RESERVE|MEM_COMMIT,PAGE_NOACCESS);
    CHECK("allocate inaccessible caller page",noaccess!=NULL);
    if(noaccess){
        CHECK("inaccessible active output returns error",active(NULL,(GUID**)noaccess)==ERROR_NOACCESS);
        CHECK("inaccessible input GUID returns error",ac(NULL,(GUID*)noaccess,&VG,&VI,NULL,(BYTE*)&d,&sz)==ERROR_NOACCESS);
        CHECK("inaccessible size returns error",dc(NULL,g,&VG,&VI,NULL,(BYTE*)&d,(DWORD*)noaccess)==ERROR_NOACCESS);
        sz=4;CHECK("inaccessible data output returns error",ac(NULL,g,&VG,&VI,NULL,noaccess,&sz)==ERROR_NOACCESS);
        VirtualFree(noaccess,0,MEM_RELEASE);
    }
    {
        BYTE *readonly=VirtualAlloc(NULL,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READONLY);
        MEMORY_BASIC_INFORMATION mbi;
        CHECK("allocate read-only caller page",readonly!=NULL);
        if(readonly){
            CHECK("read-only active output returns error",active(NULL,(GUID**)readonly)==ERROR_NOACCESS);
            sz=4;
            CHECK("read-only value output returns error",ac(NULL,g,&VG,&VI,NULL,readonly,&sz)==ERROR_NOACCESS);
            CHECK("checked copy never changes page protection",VirtualQuery(readonly,&mbi,sizeof(mbi))==sizeof(mbi)&&mbi.Protect==PAGE_READONLY);
            VirtualFree(readonly,0,MEM_RELEASE);
        }
    }
    {
        BYTE *cross=VirtualAlloc(NULL,8192,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
        DWORD oldprotect;
        CHECK("allocate two pages for cross-boundary validation",cross!=NULL);
        if(cross){
            cross[4094]=0xa5;cross[4095]=0x5a;
            if(VirtualProtect(cross+4096,4096,PAGE_NOACCESS,&oldprotect)){
                sz=4;
                CHECK("cross-page inaccessible output rejected without writing first page",ac(NULL,g,&VG,&VI,NULL,cross+4094,&sz)==ERROR_NOACCESS&&cross[4094]==0xa5&&cross[4095]==0x5a);
            }else CHECK("create inaccessible adjacent page",FALSE);
            VirtualFree(cross,0,MEM_RELEASE);
        }
    }
    CHECK("switch native active ID B with legacy non-NUL string",set_active(root,L"9302",FALSE));
    CHECK("new active scheme B has different identity",active(NULL,&g2)==0&&g2&&!same(g,g2));
    if(g2){
        CHECK("B AC/DC reflect independent values",value(ac,g2,&VG,&VI,201)&&value(dc,g2,&VG,&VI,202));
        CHECK("inactive A remains addressable",value(ac,g,&DG,&DI,103));
        q.VideoTimeoutAc=987;q.VideoTimeoutDc=654;
        CHECK("edit selected native policy without API caching",store_policy(b,&q,REG_BINARY,sizeof(q)));
        CHECK("new AC/DC values observed immediately",value(ac,g2,&VG,&VI,987)&&value(dc,g2,&VG,&VI,654));
        q.IdleDc.Action=PowerActionHibernate;
        CHECK("set non-sleep idle action",store_policy(b,&q,REG_BINARY,sizeof(q)));
        sz=4;CHECK("hibernate delay not falsely reported as sleep",dc(NULL,g2,&SG,&SI,NULL,(BYTE*)&d,&sz)==ERROR_NOT_SUPPORTED);
        q.IdleTimeoutDc=0;CHECK("disable legacy sleep timeout",store_policy(b,&q,REG_BINARY,sizeof(q)));
        CHECK("zero idle timeout is real zero",value(dc,g2,&SG,&SI,0));
        CHECK("malformed short policy blob set",store_policy(b,&q,REG_BINARY,12));
        sz=4;CHECK("short policy blob rejected",ac(NULL,g2,&VG,&VI,NULL,(BYTE*)&d,&sz)==ERROR_INVALID_DATA);
        CHECK("invalid active policy gives no allocated GUID",active(NULL,&badout)==ERROR_INVALID_DATA&&!badout);
        CHECK("wrong registry type set",store_policy(b,&q,REG_SZ,sizeof(q)));
        CHECK("wrong type rejected",dc(NULL,g2,&VG,&VI,NULL,(BYTE*)&d,&sz)==ERROR_INVALID_DATA);
        q.Revision=999;CHECK("unknown revision fixture set",store_policy(b,&q,REG_BINARY,sizeof(q)));
        CHECK("unknown policy revision rejected",ac(NULL,g2,&VG,&VI,NULL,(BYTE*)&d,&sz)==ERROR_INVALID_DATA);
        q.Revision=1;CHECK("restore valid B policy",store_policy(b,&q,REG_BINARY,sizeof(q)));
        CHECK("unimplemented write AC explicitly fails",wa(NULL,g2,&VG,&VI,1)==ERROR_CALL_NOT_IMPLEMENTED);
        CHECK("unimplemented write DC explicitly fails",wd(NULL,g2,&VG,&VI,1)==ERROR_CALL_NOT_IMPLEMENTED);
        CHECK("unimplemented modern selector explicitly fails",set(NULL,g)==ERROR_CALL_NOT_IMPLEMENTED);
        CHECK("failed writes did not change native value",value(ac,g2,&VG,&VI,987)&&value(dc,g2,&VG,&VI,654));
        CHECK("failed scheme selector did not change active",active(NULL,&g3)==0&&same(g2,g3));if(g3){LocalFree(g3);g3=NULL;}
    }
    CHECK("set malformed active numeric string",set_active(root,L"bad",TRUE));
    CHECK("malformed active does not silently select 0",active(NULL,&badout)==ERROR_INVALID_DATA&&!badout);
    CHECK("set overflow active ID",set_active(root,L"2147483648",TRUE));
    CHECK("overflow active ID rejected",active(NULL,&badout)==ERROR_INVALID_DATA&&!badout);
    CHECK("set missing active scheme",set_active(root,L"2147483647",TRUE));
    CHECK("missing active scheme not fabricated",active(NULL,&badout)==ERROR_FILE_NOT_FOUND&&!badout);
    unknown=*g;unknown.Data1=2147483647;
    sz=4;CHECK("missing inactive scheme rejected",ac(NULL,&unknown,&VG,&VI,NULL,(BYTE*)&d,&sz)==ERROR_FILE_NOT_FOUND);
    CHECK("restore native active policy A for fixture imports",set_active(root,L"9301",TRUE));
    stat=LoadLibraryW(L"A:\\PHXSTAT.DLL");CHECK("static contract fixture loads",stat!=NULL);
    if(stat){BOOL(WINAPI *f)(void)=(void*)GetProcAddress(stat,"RunStatic");CHECK("static contract reads real selected policy",f&&f());FreeLibrary(stat);}
    fw=LoadLibraryW(L"A:\\PHXFW.DLL");CHECK("forwarder fixture loads",fw!=NULL);
    if(fw){READ f=(READ)GetProcAddress(fw,"ForwardRead");CHECK("forwarder resolves real powrprof query",f&&f==ac&&value(f,g,&VG,&VI,101));FreeLibrary(fw);}
done:
    if(changed&&root)CHECK("restore original active profile value",RegSetValueExW(root,ActiveValue,0,origtype,orig,origsize)==0);
    if(g)LocalFree(g);
    if(g2)LocalFree(g2);
    if(g3)LocalFree(g3);
    if(badout)LocalFree(badout);
    if(a)RegCloseKey(a);
    if(b)RegCloseKey(b);
    if(root){if(createda)CHECK("delete disposable scheme A",RegDeleteKeyW(root,KeyA)==0);if(createdb)CHECK("delete disposable scheme B",RegDeleteKeyW(root,KeyB)==0);RegCloseKey(root);}
    if(host)FreeLibrary(host);
    if(mod)FreeLibrary(mod);
    fprintf(out,"SUMMARY pass=%u fail=%u\nCOMPLETE\n",pass,fail);fclose(out);return fail?1:0;
}
