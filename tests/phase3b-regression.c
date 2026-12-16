/* Phoenix phase 3B: native AMD64 firmware and processor topology regression. */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <stdarg.h>
#include <string.h>
typedef BOOL (WINAPI *firm_fn)(DWORD*);
typedef DWORD (WINAPI *count_fn)(WORD);
typedef WORD (WINAPI *group_fn)(void);
typedef BOOL (WINAPI *topo_fn)(LOGICAL_PROCESSOR_RELATIONSHIP,PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX,PDWORD);
typedef LONG (NTAPI *query_fn)(ULONG,PVOID,ULONG,PULONG);
static unsigned pass,fail,skip;
static FILE *report;
static void line(const char *fmt,...){
    char s[512];va_list a;va_start(a,fmt);vsnprintf(s,sizeof(s),fmt,a);va_end(a);
    fputs(s,stdout);fflush(stdout);fputs(s,report);fflush(report);
}
static void check(const char *name,BOOL ok){line("%-51s %s\n",name,ok?"PASS":"FAIL");if(ok)pass++;else fail++;}
static void missing(const char *name){line("%-51s SKIP (not exported)\n",name);skip++;}
static void verify_topology(topo_fn fn,LOGICAL_PROCESSOR_RELATIONSHIP rel,const char *name,ULONG_PTR active,DWORD count){
    DWORD n=0,small=1,provided,offset=0,cores=0,groups=0,packages=0,numa=0;
    BYTE sentinel=0xA5,*data;
    ULONG_PTR coreMask=0,packageMask=0;
    BOOL ok=TRUE,result;
    PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX e;
    char label[128];
    SetLastError(0);
    result=fn(rel,NULL,&n);
    snprintf(label,sizeof(label),"%s size negotiation",name);
    check(label,!result&&GetLastError()==ERROR_INSUFFICIENT_BUFFER&&n>=8);
    if(result||n<8||n>1024*1024)return;
    SetLastError(0);result=fn(rel,(void*)&sentinel,&small);
    snprintf(label,sizeof(label),"%s tiny buffer unchanged",name);
    check(label,!result&&GetLastError()==ERROR_INSUFFICIENT_BUFFER&&small==n&&sentinel==0xA5);
    data=HeapAlloc(GetProcessHeap(),0,n);
    if(!data){check("Topology allocation",FALSE);return;}
    provided=n;result=fn(rel,(void*)data,&provided);
    if(!result||provided!=n)ok=FALSE;
    while(ok&&offset<provided){
        if(provided-offset<8){ok=FALSE;break;}
        e=(void*)(data+offset);
        if(e->Size<8||e->Size>provided-offset||(rel!=RelationAll&&e->Relationship!=rel)){ok=FALSE;break;}
        if(e->Relationship==RelationGroup){
            groups++;
            if(e->Size<FIELD_OFFSET(SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX,Group)+sizeof(GROUP_RELATIONSHIP)||
               e->Group.MaximumGroupCount!=1||e->Group.ActiveGroupCount!=1||
               e->Group.GroupInfo[0].ActiveProcessorCount!=count||
               e->Group.GroupInfo[0].MaximumProcessorCount<count||
               e->Group.GroupInfo[0].ActiveProcessorMask!=active)ok=FALSE;
        }else if(e->Relationship==RelationProcessorCore||e->Relationship==RelationProcessorPackage){
            ULONG_PTR mask;
            if(e->Size<FIELD_OFFSET(SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX,Processor)+sizeof(PROCESSOR_RELATIONSHIP)||
               e->Processor.GroupCount!=1||e->Processor.GroupMask[0].Group!=0){ok=FALSE;break;}
            mask=e->Processor.GroupMask[0].Mask;
            if(!mask||(mask&~active))ok=FALSE;
            if(e->Relationship==RelationProcessorCore){if(coreMask&mask)ok=FALSE;coreMask|=mask;cores++;}
            else {packageMask|=mask;packages++;}
        }else if(e->Relationship==RelationNumaNode){
            numa++;
            if(e->Size<FIELD_OFFSET(SYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX,NumaNode)+sizeof(NUMA_NODE_RELATIONSHIP)||
               e->NumaNode.GroupMask.Group!=0||!e->NumaNode.GroupMask.Mask||
               (e->NumaNode.GroupMask.Mask&~active))ok=FALSE;
        }else ok=FALSE;
        offset+=e->Size;
    }
    if(offset!=provided)ok=FALSE;
    if((rel==RelationAll||rel==RelationGroup)&&groups!=1)ok=FALSE;
    if((rel==RelationAll||rel==RelationProcessorCore)&&(!cores||coreMask!=active))ok=FALSE;
    if((rel==RelationAll||rel==RelationProcessorPackage)&&count==1&&(!packages||packageMask!=active))ok=FALSE;
    if((rel==RelationAll||rel==RelationNumaNode)&&!numa)ok=FALSE;
    snprintf(label,sizeof(label),"%s records match system mask",name);
    line("  %s bytes=%lu cores=%lu groups=%lu packages=%lu numa=%lu\n",name,(unsigned long)n,(unsigned long)cores,(unsigned long)groups,(unsigned long)packages,(unsigned long)numa);
    check(label,ok);HeapFree(GetProcessHeap(),0,data);
}
int main(int argc,char **argv){
    HMODULE k=GetModuleHandleA("kernel32.dll"),nt=GetModuleHandleA("ntdll.dll");
    firm_fn firmware=(firm_fn)(void*)GetProcAddress(k,"GetFirmwareType");
    count_fn maxfn=(count_fn)(void*)GetProcAddress(k,"GetMaximumProcessorCount");
    count_fn activefn=(count_fn)(void*)GetProcAddress(k,"GetActiveProcessorCount");
    group_fn maxgroups=(group_fn)(void*)GetProcAddress(k,"GetMaximumProcessorGroupCount");
    topo_fn topo=(topo_fn)(void*)GetProcAddress(k,"GetLogicalProcessorInformationEx");
    query_fn query=(query_fn)(void*)GetProcAddress(nt,"NtQuerySystemInformation");
    SYSTEM_INFO sys;DWORD type=0;BOOL result;
    report=fopen(argc>1?argv[1]:"A:\\PHX3B.TXT","w");if(!report)return 2;
    line("PHOENIX PHASE3B (process %u-bit)\n",(unsigned)(8*sizeof(void*)));
    GetNativeSystemInfo(&sys);line("Guest CPUs=%lu active mask=0x%llx\n",(unsigned long)sys.dwNumberOfProcessors,(unsigned long long)sys.dwActiveProcessorMask);
    if(firmware){
        result=firmware(&type);check("GetFirmwareType reports BIOS test boot",result&&type==1);
        SetLastError(0);result=firmware(NULL);check("GetFirmwareType rejects null output",!result&&GetLastError()==ERROR_INVALID_PARAMETER);
    }else missing("GetFirmwareType");
    if(query){
        struct {GUID id;ULONG type;} info;ULONG n=0;LONG status;
        memset(&info,0xCC,sizeof(info));status=query(90,&info,sizeof(info),&n);
        check("Native class 90 BIOS and V1 size",status==0&&n==sizeof(info)&&info.type==1);
        status=query(90,&info,4,&n);check("Native class 90 reports required size",status==(LONG)0xC0000004&&n==sizeof(info));
    }else missing("NtQuerySystemInformation");
    if(maxfn&&activefn){
        DWORD m=maxfn(0),a=activefn(0);
        check("Maximum count matches UP supported CPU limit",m==a&&a==sys.dwNumberOfProcessors&&m==1);
        check("Maximum all groups equals group zero",maxfn(0xffff)==m);
        SetLastError(0);m=maxfn(1);check("Maximum invalid group rejected",m==0&&GetLastError()==ERROR_INVALID_PARAMETER);
    }else missing("GetMaximumProcessorCount / GetActiveProcessorCount");
    if(maxgroups)check("Maximum group count reflects kernel model",maxgroups()==1);else missing("GetMaximumProcessorGroupCount");
    if(topo){
        DWORD length=0;
        verify_topology(topo,RelationGroup,"Group",sys.dwActiveProcessorMask,sys.dwNumberOfProcessors);
        verify_topology(topo,RelationProcessorCore,"Core",sys.dwActiveProcessorMask,sys.dwNumberOfProcessors);
        verify_topology(topo,RelationNumaNode,"NUMA",sys.dwActiveProcessorMask,sys.dwNumberOfProcessors);
        verify_topology(topo,RelationProcessorPackage,"Package",sys.dwActiveProcessorMask,sys.dwNumberOfProcessors);
        verify_topology(topo,RelationAll,"All supported",sys.dwActiveProcessorMask,sys.dwNumberOfProcessors);
        SetLastError(0);result=topo(RelationAll,NULL,NULL);check("Null length rejected",!result&&GetLastError()==ERROR_INVALID_PARAMETER);
        SetLastError(0);result=topo((LOGICAL_PROCESSOR_RELATIONSHIP)123,NULL,&length);check("Unknown relationship rejected",!result&&GetLastError()==ERROR_INVALID_PARAMETER);
        SetLastError(0);result=topo(RelationCache,NULL,&length);check("Unimplemented cache info honestly rejected",!result&&GetLastError()==ERROR_NOT_SUPPORTED);
    }else missing("GetLogicalProcessorInformationEx");
    line("SUMMARY pass=%u fail=%u skip=%u\nCOMPLETE\n",pass,fail,skip);
    fclose(report);return fail?1:skip?3:0;
}
