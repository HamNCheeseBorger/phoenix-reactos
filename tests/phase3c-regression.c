/* Phoenix 3C: native x64 registry and working-set behavioral checks.
 * Only creates disposable guest registry keys and a suspended child of itself. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#define PSAPI_VERSION 1
#include <windows.h>
#include <psapi.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdint.h>

typedef LONG NTSTATUS_;
typedef struct {USHORT Length,MaximumLength;PWSTR Buffer;} US;
typedef struct {ULONG Length;HANDLE RootDirectory;US *ObjectName;ULONG Attributes;PVOID SecurityDescriptor,SecurityQualityOfService;} OA;
typedef NTSTATUS_ (NTAPI *open_ex_fn)(PHANDLE,ACCESS_MASK,OA*,ULONG);
typedef NTSTATUS_ (NTAPI *qkey_fn)(HANDLE,ULONG,PVOID,ULONG,PULONG);
typedef NTSTATUS_ (NTAPI *delete_fn)(HANDLE);
typedef NTSTATUS_ (NTAPI *qmem_fn)(HANDLE,PVOID,ULONG,PVOID,SIZE_T,PSIZE_T);
typedef BOOL (WINAPI *ws_fn)(HANDLE,PVOID,DWORD);
typedef struct {PVOID Address;ULONG_PTR Flags;} WS;
#define ST(x) ((LONG)(x))
#define VALID(f) ((f)&1)
#define PROTECTION(f) (((f)>>4)&0x7ffu)
static FILE *report;
static unsigned pass,fail,skip;
static void line(const char *fmt,...){
    char s[512];va_list a;va_start(a,fmt);vsnprintf(s,sizeof(s),fmt,a);va_end(a);
    fputs(s,stdout);fflush(stdout);fputs(s,report);fflush(report);
}
static void check(const char *name,BOOL good){line("%-53s %s\n",name,good?"PASS":"FAIL");if(good)pass++;else fail++;}
static void missing(const char *name){line("%-53s SKIP\n",name);skip++;}
static void setup_oa(OA *oa,US *us,HANDLE root,WCHAR *name){
    us->Length=(USHORT)(lstrlenW(name)*sizeof(WCHAR));us->MaximumLength=us->Length+sizeof(WCHAR);us->Buffer=name;
    memset(oa,0,sizeof(*oa));oa->Length=sizeof(*oa);oa->RootDirectory=root;oa->ObjectName=us;oa->Attributes=0x40;
}
static void registry_tests(HMODULE nt){
    open_ex_fn open=(open_ex_fn)(void*)GetProcAddress(nt,"NtOpenKeyEx");
    open_ex_fn zw=(open_ex_fn)(void*)GetProcAddress(nt,"ZwOpenKeyEx");
    qkey_fn query=(qkey_fn)(void*)GetProcAddress(nt,"NtQueryKey");
    delete_fn del=(delete_fn)(void*)GetProcAddress(nt,"NtDeleteKey");
    WCHAR path[100],name[]=L"Target",absent[]=L"Missing",ln[]=L"Link";
    HKEY root=NULL,target=NULL,link=NULL;HANDLE h=NULL;
    DWORD disposition=0,value=0x13579BDF,read=0,bytes,type;
    OA oa;US us;NTSTATUS_ st;LONG rc;
    struct {ULONG Length;WCHAR Name[512];} full;
    ULONG length=0;
    if(!open){missing("NtOpenKeyEx");return;}
    wsprintfW(path,L"Software\\Phoenix3C_%lu",GetCurrentProcessId());
    rc=RegCreateKeyExW(HKEY_CURRENT_USER,path,0,NULL,REG_OPTION_VOLATILE,KEY_ALL_ACCESS,NULL,&root,&disposition);
    check("Create disposable registry test root",rc==ERROR_SUCCESS&&root!=NULL);
    if(rc)return;
    rc=RegCreateKeyExW(root,name,0,NULL,REG_OPTION_VOLATILE,KEY_ALL_ACCESS,NULL,&target,NULL);
    check("Create target and write test value",rc==ERROR_SUCCESS&&RegSetValueExW(target,L"Payload",0,REG_DWORD,(BYTE*)&value,sizeof(value))==ERROR_SUCCESS);
    if(rc)goto cleanup;
    setup_oa(&oa,&us,root,name);
    st=open(&h,KEY_QUERY_VALUE,&oa,0);
    check("NtOpenKeyEx options zero opens existing key",st==0&&h!=NULL);
    if(st==0&&h){
        bytes=sizeof(read);type=0;rc=RegQueryValueExW((HKEY)h,L"Payload",NULL,&type,(BYTE*)&read,&bytes);
        check("Opened key returns genuine stored value",rc==ERROR_SUCCESS&&type==REG_DWORD&&read==value);
        check("Query-only handle cannot write",RegSetValueExW((HKEY)h,L"Payload",0,REG_DWORD,(BYTE*)&value,sizeof(value))==ERROR_ACCESS_DENIED);
        CloseHandle(h);h=NULL;
    }
    if(zw){
        h=NULL;st=zw(&h,KEY_QUERY_VALUE,&oa,0);check("ZwOpenKeyEx native alias works",st==0&&h);if(st==0&&h)CloseHandle(h);h=NULL;
    }else missing("ZwOpenKeyEx");
    st=open(&h,KEY_QUERY_VALUE,&oa,0x80000000);
    check("Invalid registry open options rejected",st==ST(0xc00000f2));
    st=open(&h,KEY_QUERY_VALUE,&oa,REG_OPTION_BACKUP_RESTORE);
    check("Unimplemented privileged backup open rejected",st==ST(0xc00000bb));
    setup_oa(&oa,&us,root,absent);h=NULL;st=open(&h,KEY_QUERY_VALUE,&oa,0);
    check("Missing key is not created by open",st==ST(0xc0000034)&&h==NULL);
    if(!query){missing("NtQueryKey for symbolic link test");goto cleanup;}
    memset(&full,0,sizeof(full));st=query(target,3,&full,sizeof(full),&length);
    check("Query absolute target registry path",st==0&&full.Length>0&&full.Length<=sizeof(full.Name));
    if(st!=0||!full.Length||full.Length>sizeof(full.Name))goto cleanup;
    rc=RegCreateKeyExW(root,ln,0,NULL,REG_OPTION_CREATE_LINK|REG_OPTION_VOLATILE,KEY_ALL_ACCESS,NULL,&link,NULL);
    check("Create disposable registry symbolic link",rc==ERROR_SUCCESS&&link!=NULL);
    if(rc)goto cleanup;
    rc=RegSetValueExW(link,L"SymbolicLinkValue",0,REG_LINK,(BYTE*)full.Name,full.Length);
    check("Set symbolic link to real target path",rc==ERROR_SUCCESS);
    RegCloseKey(link);link=NULL;
    if(rc)goto cleanup;
    setup_oa(&oa,&us,root,ln);h=NULL;st=open(&h,KEY_QUERY_VALUE,&oa,0);
    check("Normal extended open follows symbolic link",st==0&&h);
    if(st==0&&h){bytes=sizeof(read);type=0;read=0;rc=RegQueryValueExW((HKEY)h,L"Payload",NULL,&type,(BYTE*)&read,&bytes);check("Followed link reaches correct target value",rc==ERROR_SUCCESS&&read==value);CloseHandle(h);h=NULL;}
    st=open(&h,KEY_QUERY_VALUE|DELETE,&oa,REG_OPTION_OPEN_LINK);
    check("OPEN_LINK opens the link object itself",st==0&&h);
    if(st==0&&h){
        WCHAR data[512];bytes=sizeof(data);type=0;rc=RegQueryValueExW((HKEY)h,L"SymbolicLinkValue",NULL,&type,(BYTE*)data,&bytes);
        check("Link object returns original REG_LINK data",rc==ERROR_SUCCESS&&type==REG_LINK&&bytes==full.Length&&!memcmp(data,full.Name,bytes));
        if(del)del(h);CloseHandle(h);h=NULL;
    }
cleanup:
    if(link)RegCloseKey(link);
    if(target)RegCloseKey(target);
    if(root){RegDeleteKeyW(root,L"Target");RegCloseKey(root);}
    RegDeleteKeyW(HKEY_CURRENT_USER,path);
}

static void memory_tests(HMODULE k,HMODULE nt){
    ws_fn ws=(ws_fn)(void*)GetProcAddress(k,"K32QueryWorkingSetEx");
    qmem_fn qmem=(qmem_fn)(void*)GetProcAddress(nt,"NtQueryVirtualMemory");
    HANDLE self=GetCurrentProcess(),restricted=NULL,map=NULL;
    SYSTEM_INFO info;DWORD old,err;BYTE *p=NULL,*mapped=NULL;
    WS entries[4];BOOL ok;SIZE_T got=0;NTSTATUS_ st;
    if(!ws){missing("K32QueryWorkingSetEx");return;}
    GetSystemInfo(&info);
    SIZE_T page=info.dwPageSize;
    p=VirtualAlloc(NULL,3*page,MEM_RESERVE,PAGE_READWRITE);
    check("Reserve three pages",p!=NULL);
    if(!p)return;
    check("Commit two pages",VirtualAlloc(p,2*page,MEM_COMMIT,PAGE_READWRITE)==p);
    *(volatile BYTE*)p=37;
    entries[0]=(WS){p,~(ULONG_PTR)0};
    entries[1]=(WS){p+page,~(ULONG_PTR)0};
    entries[2]=(WS){p+2*page,~(ULONG_PTR)0};
    entries[3]=(WS){(void*)(ULONG_PTR)-1,~(ULONG_PTR)0};
    ok=ws(self,entries,sizeof(entries));
    line("  First flags=%llx second=%llx reserved=%llx invalid=%llx\n",(unsigned long long)entries[0].Flags,(unsigned long long)entries[1].Flags,(unsigned long long)entries[2].Flags,(unsigned long long)entries[3].Flags);
    check("Multi-page query succeeds and preserves addresses",ok&&entries[0].Address==p&&entries[1].Address==p+page&&entries[2].Address==p+2*page);
    check("Touched private page valid with actual RW protection",ok&&VALID(entries[0].Flags)&&PROTECTION(entries[0].Flags)==PAGE_READWRITE);
    check("Untouched committed page not resident",ok&&!VALID(entries[1].Flags));
    check("Reserved page invalid, no bogus attributes",ok&&entries[2].Flags==0);
    check("Out-of-user-range address invalid",ok&&entries[3].Flags==0);
    *(volatile BYTE*)(p+page)=92;entries[1].Flags=0;
    check("Touching second page changes its residency",ws(self,&entries[1],sizeof(WS))&&VALID(entries[1].Flags));
    ok=VirtualProtect(p,page,PAGE_READONLY,&old);entries[0].Flags=0;
    check("Read-only protection reflected after protect",ok&&ws(self,&entries[0],sizeof(WS))&&VALID(entries[0].Flags)&&PROTECTION(entries[0].Flags)==PAGE_READONLY);
    if(qmem){
        entries[0].Flags=0;st=qmem(self,NULL,4,&entries[0],sizeof(WS),&got);
        check("Native class 4 fills result and returns length",st==0&&got==sizeof(WS)&&VALID(entries[0].Flags));
        st=qmem(self,NULL,1,&entries[0],sizeof(WS),&got);
        check("Unsupported class no longer pretends success",st==ST(0xc0000003));
    }else missing("NtQueryVirtualMemory");
    SetLastError(0);ok=ws(self,entries,sizeof(WS)-1);err=GetLastError();
    check("Malformed array size rejected",!ok&&err!=0);
    SetLastError(0);ok=ws(NULL,entries,sizeof(WS));err=GetLastError();
    check("Invalid process handle rejected",!ok&&err!=0);
    restricted=OpenProcess(PROCESS_VM_READ,FALSE,GetCurrentProcessId());
    check("Obtain process handle without query permission",restricted!=NULL);
    if(restricted){SetLastError(0);ok=ws(restricted,entries,sizeof(WS));check("Working-set query enforces access rights",!ok&&GetLastError()==ERROR_ACCESS_DENIED);CloseHandle(restricted);}
    map=CreateFileMappingA(INVALID_HANDLE_VALUE,NULL,PAGE_READWRITE,0,(DWORD)page,NULL);
    if(map)mapped=MapViewOfFile(map,FILE_MAP_WRITE,0,0,page);
    check("Create and map a shared page",mapped!=NULL);
    if(mapped){
        *(volatile BYTE*)mapped=0x71;
        entries[0]=(WS){mapped,0};ok=ws(self,entries,sizeof(WS));
        line("  Mapped flags=%llx\n",(unsigned long long)entries[0].Flags);
        check("Touched mapped page reports valid and RW protection",ok&&VALID(entries[0].Flags)&&PROTECTION(entries[0].Flags)==PAGE_READWRITE);
        UnmapViewOfFile(mapped);
    }
    if(map)CloseHandle(map);
    ok=VirtualFree(p+page,page,MEM_DECOMMIT);
    entries[0]=(WS){p+page,~(ULONG_PTR)0};
    check("Decommitted page no longer valid",ok&&ws(self,entries,sizeof(WS))&&entries[0].Flags==0);
    VirtualFree(p,0,MEM_RELEASE);
    entries[0]=(WS){p,~(ULONG_PTR)0};
    check("Released private allocation no longer valid",ws(self,entries,sizeof(WS))&&entries[0].Flags==0);
}
static void remote_test(HMODULE k){
    ws_fn ws=(ws_fn)(void*)GetProcAddress(k,"K32QueryWorkingSetEx");
    if(!ws)return;
    STARTUPINFOA si;PROCESS_INFORMATION pi;CHAR path[MAX_PATH],cmd[MAX_PATH+20];
    PVOID remote=NULL;SIZE_T wrote=0;BYTE byte=42;WS e;BOOL ok;
    memset(&si,0,sizeof(si));si.cb=sizeof(si);memset(&pi,0,sizeof(pi));
    GetModuleFileNameA(NULL,path,sizeof(path));snprintf(cmd,sizeof(cmd),"\"%s\" --child",path);
    ok=CreateProcessA(path,cmd,NULL,NULL,FALSE,CREATE_SUSPENDED,NULL,NULL,&si,&pi);
    check("Create disposable suspended child process",ok);
    if(!ok)return;
    remote=VirtualAllocEx(pi.hProcess,NULL,4096,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    ok=remote&&WriteProcessMemory(pi.hProcess,remote,&byte,1,&wrote)&&wrote==1;
    check("Touch remote process private allocation",ok);
    if(ok){e=(WS){remote,0};ok=ws(pi.hProcess,&e,sizeof(e));line("  Remote flags=%llx\n",(unsigned long long)e.Flags);check("Remote process residency and protection returned",ok&&VALID(e.Flags)&&PROTECTION(e.Flags)==PAGE_READWRITE);}
    if(remote)VirtualFreeEx(pi.hProcess,remote,0,MEM_RELEASE);
    TerminateProcess(pi.hProcess,0);WaitForSingleObject(pi.hProcess,3000);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
}
int main(int argc,char **argv){
    HMODULE k=GetModuleHandleA("kernel32.dll"),nt=GetModuleHandleA("ntdll.dll");
    if(argc>1&&!strcmp(argv[1],"--child"))return 0;
    report=fopen(argc>1?argv[1]:"A:\\PHX3C.TXT","w");if(!report)return 2;
    line("PHOENIX PHASE 3C (process %u-bit)\n",(unsigned)(sizeof(void*)*8));
    registry_tests(nt);memory_tests(k,nt);remote_test(k);
    line("SUMMARY pass=%u fail=%u skip=%u\nCOMPLETE\n",pass,fail,skip);
    fclose(report);return fail?1:skip?3:0;
}
