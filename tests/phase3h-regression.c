/* Phoenix Phase 3H: native AMD64 AppModel identity and empty deployment namespace.
 * Dynamically resolve candidate exports; import only older runtime APIs. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <wchar.h>
#include <string.h>
#include <io.h>

#define NO_PACKAGE 15700L
#define FULL_INFO 0x100
#define SENTINEL 0x1234aa55
typedef struct {
    UINT32 reserved, architecture;
    union { UINT64 value; struct { USHORT revision, build, minor, major; } parts; } version;
    PWSTR name, publisher, resource, publisherId;
} TEST_ID;
typedef LONG (WINAPI *PARSE)(PCWSTR,UINT32,UINT32*,BYTE*);
typedef LONG (WINAPI *CONVERT)(PCWSTR,UINT32*,PWSTR);
typedef LONG (WINAPI *SPLIT)(PCWSTR,UINT32*,PWSTR,UINT32*,PWSTR);
typedef LONG (WINAPI *ENUM)(PCWSTR,UINT32*,PWSTR*,UINT32*,PWSTR);
typedef LONG (WINAPI *CURRENT)(UINT32*,PWSTR);

static PARSE parse;
static CONVERT family,path;
static SPLIT split;
static ENUM enumerate;
static CURRENT current[3];
static FILE *report;
static int pass,fail;
static const WCHAR valid[]=L"Phoenix.Example_12.34.56.78_x64_en-US_8wekyb3d8bbwe";
static const WCHAR fam[]=L"Phoenix.Example_8wekyb3d8bbwe";
static void check(const char *msg, BOOL ok)
{
    printf("%-65s %s\n",msg,ok?"PASS":"FAIL");
    fprintf(report,"%-65s %s\n",msg,ok?"PASS":"FAIL");
    fflush(report);
    FlushFileBuffers((HANDLE)_get_osfhandle(_fileno(report)));
    if(ok) ++pass; else ++fail;
}
static BOOL allbyte(const void *p, size_t n, BYTE v)
{
    const BYTE *b=p;
    while(n--) if(*b++!=v) return FALSE;
    return TRUE;
}
static BOOL inside(PWSTR p, BYTE *b, UINT32 n)
{
    return (ULONG_PTR)p >= (ULONG_PTR)b+sizeof(TEST_ID) &&
           (ULONG_PTR)p < (ULONG_PTR)b+n;
}
static BOOL parse_arch(PCWSTR full,UINT32 expected)
{
    union { TEST_ID id; BYTE raw[512]; } u;
    UINT32 n=sizeof(u);
    return parse(full,0,&n,u.raw)==ERROR_SUCCESS && u.id.architecture==expected;
}
int main(int argc,char **argv)
{
    HMODULE k=GetModuleHandleA("kernel32.dll");
    union { TEST_ID id; BYTE raw[512]; } u;
    UINT32 n,m,need,count,i; DWORD old;
    WCHAR out[160],name[64],pub[20],maxname[51],maxres[31],maxfull[128],maxfam[65];
    PWSTR ptrs[2];
    WCHAR *edge;
    BYTE *pages;
    LONG ret;
    const struct { const char *name; PCWSTR text; } bad[]={
        {"Name too short",L"ab_1.2.3.4_x64__8wekyb3d8bbwe"},
        {"Illegal slash in name",L"Abc/def_1.2.3.4_x64__8wekyb3d8bbwe"},
        {"Illegal space in name",L"Abc def_1.2.3.4_x64__8wekyb3d8bbwe"},
        {"Reserved device name",L"CON_1.2.3.4_x64__8wekyb3d8bbwe"},
        {"Reserved device prefix",L"lPt9.foo_1.2.3.4_x64__8wekyb3d8bbwe"},
        {"Trailing dot",L"abc._1.2.3.4_x64__8wekyb3d8bbwe"},
        {"Reserved punycode prefix",L"xn--abc_1.2.3.4_x64__8wekyb3d8bbwe"},
        {"Reserved punycode segment",L"abc.xn--bad_1.2.3.4_x64__8wekyb3d8bbwe"},
        {"Version overflow",L"abc_65536.2.3.4_x64__8wekyb3d8bbwe"},
        {"Missing version field",L"abc_1.2.3_x64__8wekyb3d8bbwe"},
        {"Extra version field",L"abc_1.2.3.4.5_x64__8wekyb3d8bbwe"},
        {"Nondecimal version",L"abc_1.2x.3.4_x64__8wekyb3d8bbwe"},
        {"Negative version",L"abc_-1.2.3.4_x64__8wekyb3d8bbwe"},
        {"Empty version field",L"abc_1..3.4_x64__8wekyb3d8bbwe"},
        {"Unknown architecture",L"abc_1.2.3.4_mips__8wekyb3d8bbwe"},
        {"Malformed resource",L"abc_1.2.3.4_x64_../_8wekyb3d8bbwe"},
        {"Short publisher",L"abc_1.2.3.4_x64__8weky"},
        {"Forbidden publisher character",L"abc_1.2.3.4_x64__8wekyb3d8bbie"},
        {"Extra field",L"abc_1.2.3.4_x64__8wekyb3d8bbwe_more"},
        {"Unicode outside grammar",L"abc\x00e9_1.2.3.4_x64__8wekyb3d8bbwe"},
        {"Missing separators",L"abc"}
    };
    if(argc<2 || !(report=fopen(argv[1],"w"))) return 2;
    fprintf(report,"PHOENIX PHASE 3H AppModel (%u-bit)\n",(unsigned)(sizeof(void*)*8));
    parse=(PARSE)GetProcAddress(k,"PackageIdFromFullName");
    family=(CONVERT)GetProcAddress(k,"PackageFamilyNameFromFullName");
    split=(SPLIT)GetProcAddress(k,"PackageNameAndPublisherIdFromFamilyName");
    enumerate=(ENUM)GetProcAddress(k,"GetPackagesByPackageFamily");
    path=(CONVERT)GetProcAddress(k,"GetPackagePathByFullName");
    current[0]=(CURRENT)GetProcAddress(k,"GetCurrentPackageFullName");
    current[1]=(CURRENT)GetProcAddress(k,"GetCurrentPackageFamilyName");
    current[2]=(CURRENT)GetProcAddress(k,"GetCurrentPackagePath");
    check("PackageIdFromFullName export",parse!=NULL);
    check("PackageFamilyNameFromFullName export",family!=NULL);
    check("PackageNameAndPublisherIdFromFamilyName export",split!=NULL);
    check("GetPackagesByPackageFamily export",enumerate!=NULL);
    check("GetPackagePathByFullName export",path!=NULL);
    check("GetCurrentPackageFullName export",current[0]!=NULL);
    check("GetCurrentPackageFamilyName export",current[1]!=NULL);
    check("GetCurrentPackagePath export",current[2]!=NULL);
    if(!parse||!family||!split||!enumerate||!path||!current[0]||!current[1]||!current[2]) goto done;
    n=0; SetLastError(SENTINEL);
    ret=parse(valid,0,&n,NULL); old=GetLastError();
    need=sizeof(TEST_ID)+(wcslen(L"Phoenix.Example")+1+wcslen(L"en-US")+1+14)*sizeof(WCHAR);
    check("Basic identity sizing is exact bytes",ret==ERROR_INSUFFICIENT_BUFFER&&n==need);
    check("LONG-returning sizing preserves LastError",old==SENTINEL);
    memset(u.raw,0xa5,sizeof(u)); n=need-1;
    check("Short ID buffer rejected with required byte count",parse(valid,0,&n,u.raw)==ERROR_INSUFFICIENT_BUFFER&&n==need);
    check("Short ID leaves buffer untouched",allbyte(u.raw,sizeof(u),0xa5));
    n=need;
    ret=parse(valid,0,&n,u.raw);
    check("Parse fills ABI-sized PACKAGE_ID",ret==ERROR_SUCCESS&&n==need);
    if(ret) goto done;
    check("Basic identity architecture and version",u.id.architecture==9&&u.id.version.parts.major==12&&u.id.version.parts.minor==34&&u.id.version.parts.build==56&&u.id.version.parts.revision==78);
    check("Basic identity reserved and publisher certificate fields empty",u.id.reserved==0&&u.id.publisher==NULL);
    check("All returned strings live inside caller buffer",inside(u.id.name,u.raw,n)&&inside(u.id.resource,u.raw,n)&&inside(u.id.publisherId,u.raw,n));
    check("Name resource and publisher ID match",!wcscmp(u.id.name,L"Phoenix.Example")&&!wcscmp(u.id.resource,L"en-US")&&!wcscmp(u.id.publisherId,L"8wekyb3d8bbwe"));
    check("ID exact output does not touch following canary",allbyte(u.raw+n,sizeof(u)-n,0xa5));
    n=sizeof(u);
    check("Nonzero buffer capacity without buffer rejected",parse(valid,0,&n,NULL)==ERROR_INVALID_PARAMETER);
    check("Unknown parse flags rejected",parse(valid,0x80000000,&n,u.raw)==ERROR_INVALID_PARAMETER);
    check("Missing size pointer rejected",parse(valid,0,NULL,u.raw)==ERROR_INVALID_PARAMETER);
    check("Null name rejected",parse(NULL,0,&n,u.raw)==ERROR_INVALID_PARAMETER);
    n=0; check("Full identity cannot authenticate an undeployed package",parse(valid,FULL_INFO,&n,NULL)==ERROR_NOT_FOUND);
    check("x86 syntax recognized",parse_arch(L"abc_1.2.3.4_x86__8wekyb3d8bbwe",0));
    check("arm syntax recognized",parse_arch(L"abc_1.2.3.4_arm__8wekyb3d8bbwe",5));
    check("arm64 syntax recognized",parse_arch(L"abc_1.2.3.4_arm64__8wekyb3d8bbwe",12));
    check("neutral/bundle syntax recognized",parse_arch(L"abc_1.2.3.4_neutral_~_8wekyb3d8bbwe",11));
    check("x86a64 syntax recognized without advertising execution",parse_arch(L"abc_1.2.3.4_x86a64__8wekyb3d8bbwe",14));
    check("Ordinal case-insensitive architecture and publisher ID",parse_arch(L"abc_1.2.3.4_X64__8WEKYB3D8BBWE",9));
    n=sizeof(u); ret=parse(L"abc_65535.65535.65535.65535_x64__8wekyb3d8bbwe",0,&n,u.raw);
    check("Maximum version accepted; empty resource is a NUL string",!ret&&u.id.version.value==UINT64_MAX&&u.id.resource[0]==0);
    for(i=0;i<ARRAYSIZE(bad);i++)
    {
        n=sizeof(u); memset(u.raw,0xa5,sizeof(u));
        check(bad[i].name,parse(bad[i].text,0,&n,u.raw)==ERROR_INVALID_PARAMETER&&n==sizeof(u)&&allbyte(u.raw,sizeof(u),0xa5));
    }
    n=0; check("Family sizing uses characters including NUL",family(valid,&n,NULL)==ERROR_INSUFFICIENT_BUFFER&&n==ARRAYSIZE(fam));
    memset(out,0xa5,sizeof(out)); n=ARRAYSIZE(fam)-1;
    check("Short family output untouched",family(valid,&n,out)==ERROR_INSUFFICIENT_BUFFER&&n==ARRAYSIZE(fam)&&allbyte(out,sizeof(out),0xa5));
    n=ARRAYSIZE(out);
    check("Full name converts to correct family",!family(valid,&n,out)&&!wcscmp(out,fam)&&n==ARRAYSIZE(fam)&&out[n]==0xa5a5);
    wcscpy(out,valid); n=ARRAYSIZE(out);
    check("Overlapping input and output supported by captured name",!family(out,&n,out)&&!wcscmp(out,fam));
    n=m=0; check("Family split reports both required lengths",split(fam,&n,NULL,&m,NULL)==ERROR_INSUFFICIENT_BUFFER&&n==ARRAYSIZE(L"Phoenix.Example")&&m==14);
    memset(name,0xa5,sizeof(name)); memset(pub,0xa5,sizeof(pub)); n=ARRAYSIZE(name); m=13;
    check("Short one of two outputs writes neither string",split(fam,&n,name,&m,pub)==ERROR_INSUFFICIENT_BUFFER&&allbyte(name,sizeof(name),0xa5)&&allbyte(pub,sizeof(pub),0xa5)&&m==14);
    n=ARRAYSIZE(name);m=ARRAYSIZE(pub);
    check("Split returns independent exact name and publisher ID",!split(fam,&n,name,&m,pub)&&!wcscmp(name,L"Phoenix.Example")&&!wcscmp(pub,L"8wekyb3d8bbwe")&&name[n]==0xa5a5&&pub[m]==0xa5a5);
    n=m=0;check("Malformed family rejected",split(L"abc_8wekyb3d8bbwe_extra",&n,NULL,&m,NULL)==ERROR_INVALID_PARAMETER);
    n=m=0;check("Null family rejected",split(NULL,&n,NULL,&m,NULL)==ERROR_INVALID_PARAMETER);
    n=m=0;check("Family missing length rejected",split(fam,NULL,NULL,&m,NULL)==ERROR_INVALID_PARAMETER);

    for(i=0;i<50;++i) maxname[i]=L'a';
    maxname[50]=0;
    for(i=0;i<30;++i) maxres[i]=L'r';
    maxres[30]=0;
    swprintf(maxfull,ARRAYSIZE(maxfull),L"%ls_65535.65535.65535.65535_neutral_%ls_8wekyb3d8bbwe",maxname,maxres);
    swprintf(maxfam,ARRAYSIZE(maxfam),L"%ls_8wekyb3d8bbwe",maxname);
    n=ARRAYSIZE(out);
    check("Maximum 127-character full name and 64-character family",wcslen(maxfull)==127&&wcslen(maxfam)==64&&!family(maxfull,&n,out)&&n==65&&!wcscmp(out,maxfam));
    n=sizeof(u); check("Maximum package ID fits and parses",!parse(maxfull,0,&n,u.raw)&&wcslen(u.id.name)==50&&wcslen(u.id.resource)==30);

    count=n=0; SetLastError(SENTINEL);
    ret=enumerate(fam,&count,NULL,&n,NULL);old=GetLastError();
    check("Valid uninstalled family enumeration succeeds empty",!ret&&count==0&&n==0);
    check("Successful empty query preserves LastError",old==SENTINEL);
    ptrs[0]=(PWSTR)(ULONG_PTR)0x1234; ptrs[1]=(PWSTR)(ULONG_PTR)0x5678; memset(out,0xa5,sizeof(out));count=2;n=ARRAYSIZE(out);
    check("Empty catalog ignores surplus result buffers",!enumerate(fam,&count,ptrs,&n,out)&&!count&&!n&&ptrs[0]==(PWSTR)(ULONG_PTR)0x1234&&ptrs[1]==(PWSTR)(ULONG_PTR)0x5678&&allbyte(out,sizeof(out),0xa5));
    count=2;n=0;check("Enumeration rejects missing names buffer with capacity",enumerate(fam,&count,NULL,&n,NULL)==ERROR_INVALID_PARAMETER&&count==2);
    count=n=0;check("Invalid family not confused with empty result",enumerate(L"invalid",&count,NULL,&n,NULL)==ERROR_INVALID_PARAMETER);
    count=n=0;check("Enumeration requires count and length pointers",enumerate(fam,NULL,NULL,&n,NULL)==ERROR_INVALID_PARAMETER&&enumerate(fam,&count,NULL,NULL,NULL)==ERROR_INVALID_PARAMETER);
    n=0;check("Valid undeployed path query returns not found",path(valid,&n,NULL)==ERROR_NOT_FOUND);
    n=ARRAYSIZE(out);memset(out,0xa5,sizeof(out));
    check("Undeployed path query leaves output untouched",path(valid,&n,out)==ERROR_NOT_FOUND&&n==ARRAYSIZE(out)&&allbyte(out,sizeof(out),0xa5));
    n=0;check("Malformed full name path query fails validation",path(L"not a package",&n,NULL)==ERROR_INVALID_PARAMETER);
    n=0;check("Path requires length",path(valid,NULL,NULL)==ERROR_INVALID_PARAMETER);
    for(i=0;i<3;++i)
    {
        char msg[80];
        n=0;SetLastError(SENTINEL);
        sprintf(msg,"Current query %u reports no package with no buffer",i);
        check(msg,current[i](&n,NULL)==NO_PACKAGE&&n==0&&GetLastError()==SENTINEL);
        n=ARRAYSIZE(out);memset(out,0xa5,sizeof(out));
        sprintf(msg,"Current query %u preserves output and length",i);
        check(msg,current[i](&n,out)==NO_PACKAGE&&n==ARRAYSIZE(out)&&allbyte(out,sizeof(out),0xa5));
        sprintf(msg,"Current query %u rejects null length",i);
        check(msg,current[i](NULL,NULL)==ERROR_INVALID_PARAMETER);
    }
    pages=VirtualAlloc(NULL,8192,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    check("Allocated two-page boundary fixture",pages!=NULL);
    if(pages)
    {
        check("Inaccessible following page",VirtualProtect(pages+4096,4096,PAGE_NOACCESS,&old));
        edge=(PWSTR)(pages+4096-sizeof(maxfull));
        memcpy(edge,maxfull,sizeof(maxfull)); n=ARRAYSIZE(out);
        check("Maximum identity at page boundary never overreads",!family(edge,&n,out)&&!wcscmp(out,maxfam));
        for(i=0;i<ARRAYSIZE(maxfull);i++)edge[i]='a';
        n=ARRAYSIZE(out);
        check("Unterminated overlong identity rejected without overread",family(edge,&n,out)==ERROR_INVALID_PARAMETER);
        n=ARRAYSIZE(out);check("Inaccessible input rejected by protected capture",family((PWSTR)(pages+4096),&n,out)==ERROR_NOACCESS);
        n=ARRAYSIZE(out);check("Inaccessible output rejected by protected copy",family(valid,&n,(PWSTR)(pages+4096))==ERROR_NOACCESS);
        check("Inaccessible length pointer rejected by protected query",path(valid,(UINT32*)(pages+4096),out)==ERROR_NOACCESS);
        VirtualFree(pages,0,MEM_RELEASE);
    }
done:
    printf("SUMMARY pass=%d fail=%d skip=0\nCOMPLETE\n",pass,fail);
    fprintf(report,"SUMMARY pass=%d fail=%d skip=0\nCOMPLETE\n",pass,fail);
    fclose(report);
    return fail?1:0;
}
