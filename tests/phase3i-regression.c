#define _WIN32_WINNT 0x0600
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <io.h>
#include <string.h>
#include <wchar.h>

typedef INT (WSAAPI *GW)(PCWSTR, PCWSTR, DWORD, LPGUID, const ADDRINFOEXW *, PADDRINFOEXW *, struct timeval *, LPOVERLAPPED, LPLOOKUPSERVICE_COMPLETION_ROUTINE, LPHANDLE);
typedef INT (WSAAPI *GA)(PCSTR, PCSTR, DWORD, LPGUID, const ADDRINFOEXA *, PADDRINFOEXA *, struct timeval *, LPOVERLAPPED, LPLOOKUPSERVICE_COMPLETION_ROUTINE, LPHANDLE);
typedef VOID (WSAAPI *FW)(PADDRINFOEXW);
typedef VOID (WSAAPI *FA)(PADDRINFOEXA);
typedef INT (WSAAPI *CANCEL)(LPHANDLE);
typedef INT (WSAAPI *RESULT)(LPOVERLAPPED);
static GW wide; static GA ansi; static FW freew; static FA freea; static CANCEL cancel; static RESULT result;
static FILE *out; static int pass, fail;
#define CHECK(label, expr) do { int ok = !!(expr); fprintf(out,"%s %s\n",ok?"PASS":"FAIL",label); if(ok) ++pass; else ++fail; fflush(out); } while(0)
static ADDRINFOEXW hints(int af, int flags) {
    ADDRINFOEXW h; memset(&h,0,sizeof(h)); h.ai_family=af; h.ai_flags=flags; h.ai_socktype=SOCK_STREAM; h.ai_protocol=IPPROTO_TCP; return h;
}
static int ipv4(PADDRINFOEXW r, unsigned char first, unsigned char last, int port) {
    struct sockaddr_in *s; unsigned char *b;
    if(!r||r->ai_family!=AF_INET||r->ai_addrlen!=sizeof(*s)||!r->ai_addr) return 0;
    s=(struct sockaddr_in*)r->ai_addr; b=(unsigned char*)&s->sin_addr;
    return s->sin_family==AF_INET&&ntohs(s->sin_port)==port&&b[0]==first&&b[1]==0&&b[2]==0&&b[3]==last&&r->ai_protocol==IPPROTO_TCP&&r->ai_socktype==SOCK_STREAM;
}
static int ipv6(PADDRINFOEXW r, int last, int port) {
    struct sockaddr_in6 *s; unsigned char *b; int i;
    if(!r||r->ai_family!=AF_INET6||r->ai_addrlen!=sizeof(*s)||!r->ai_addr) return 0;
    s=(struct sockaddr_in6*)r->ai_addr; b=(unsigned char*)&s->sin6_addr;
    for(i=0;i<15;i++) if(b[i]) return 0;
    return s->sin6_family==AF_INET6&&ntohs(s->sin6_port)==port&&b[15]==last&&r->ai_protocol==IPPROTO_TCP;
}
static HANDLE cb_event; static volatile LONG cb_count; static DWORD cb_error, cb_bytes; static LPOVERLAPPED cb_ov;
static VOID CALLBACK completed(DWORD error, DWORD bytes, LPOVERLAPPED ov) {
    cb_error=error; cb_bytes=bytes; cb_ov=ov; InterlockedIncrement(&cb_count); SetEvent(cb_event);
}
int main(int argc,char **argv) {
    HMODULE dll=LoadLibraryA("ws2_32.dll"); WSADATA ws; ADDRINFOEXW h; ADDRINFOEXA ha;
    PADDRINFOEXW r=NULL,p; PADDRINFOEXA a=NULL; OVERLAPPED ov,ov2; HANDLE token=NULL,old=NULL,token2=NULL;
    struct timeval zero={0,0}, finite={2,0}; INT rc,cr,st; int v4,v6,won=0,completed_ok=0,all=1,late=1,stale=1,i;
    GUID unknown={1,2,3,{4}}; void *unreadable;
    out=fopen(argc>1?argv[1]:"phx3i.txt","w"); if(!out) return 1;
    fprintf(out,"Phoenix ReactOS Phase 3I native AMD64 resolver\n");
    CHECK("ws2_32 loaded",dll!=NULL);
    if(!dll) goto done;
    wide=(GW)GetProcAddress(dll,"GetAddrInfoExW"); ansi=(GA)GetProcAddress(dll,"GetAddrInfoExA");
    freew=(FW)GetProcAddress(dll,"FreeAddrInfoExW"); freea=(FA)GetProcAddress(dll,"FreeAddrInfoEx");
    cancel=(CANCEL)GetProcAddress(dll,"GetAddrInfoExCancel"); result=(RESULT)GetProcAddress(dll,"GetAddrInfoExOverlappedResult");
    fprintf(out,"INFO export addresses W=%p A=%p freeW=%p freeA=%p cancel=%p result=%p\n",(void*)wide,(void*)ansi,(void*)freew,(void*)freea,(void*)cancel,(void*)result);
    CHECK("six callable exports",wide&&ansi&&freew&&freea&&cancel&&result);
    if(!wide||!ansi||!freew||!freea||!cancel||!result) goto done;
    h=hints(AF_INET,AI_NUMERICHOST);
    CHECK("startup required",wide(L"127.0.0.1",L"443",NS_ALL,NULL,&h,&r,NULL,NULL,NULL,NULL)==WSANOTINITIALISED);
    rc=WSAStartup(MAKEWORD(2,2),&ws); CHECK("WSAStartup",rc==0); if(rc) goto done;
    h=hints(AF_INET,AI_NUMERICHOST|AI_CANONNAME);
    rc=wide(L"127.0.0.1",L"443",NS_ALL,NULL,&h,&r,NULL,NULL,NULL,NULL);
    CHECK("IPv4 numeric result",rc==0&&ipv4(r,127,1,443)&&!r->ai_next);
    CHECK("IPv4 canonical name",r&&r->ai_canonname&&!wcscmp(r->ai_canonname,L"127.0.0.1"));
    freew(r); r=NULL;
    h=hints(AF_INET6,AI_NUMERICHOST);
    rc=wide(L"::1",L"80",NS_DNS,NULL,&h,&r,NULL,NULL,NULL,NULL);
    CHECK("IPv6 numeric result",rc==0&&ipv6(r,1,80)&&!r->ai_next); freew(r); r=NULL;
    h=hints(AF_UNSPEC,0);
    rc=wide(L"localhost",L"123",NS_ALL,NULL,&h,&r,NULL,NULL,NULL,NULL);
    v4=v6=0; for(p=r;p;p=p->ai_next){v4+=ipv4(p,127,1,123);v6+=ipv6(p,1,123);}
    CHECK("dual-family localhost",rc==0&&v4==1&&v6==1); freew(r); r=NULL;
    h.ai_flags=AI_PASSIVE;
    rc=wide(NULL,L"123",NS_ALL,NULL,&h,&r,NULL,NULL,NULL,NULL);
    v4=v6=0; for(p=r;p;p=p->ai_next){v4+=ipv4(p,0,0,123);v6+=ipv6(p,0,123);}
    CHECK("dual-family wildcard",rc==0&&v4==1&&v6==1); freew(r); r=NULL;
    memset(&ha,0,sizeof(ha)); ha.ai_family=AF_INET; ha.ai_flags=AI_CANONNAME|AI_NUMERICHOST; ha.ai_socktype=SOCK_STREAM; ha.ai_protocol=IPPROTO_TCP;
    rc=ansi("127.0.0.1","443",NS_ALL,NULL,&ha,&a,NULL,NULL,NULL,NULL);
    CHECK("ANSI synchronous IPv4",rc==0&&a&&ipv4((PADDRINFOEXW)a,127,1,443));
    CHECK("ANSI canonical encoding",a&&a->ai_canonname&&!strcmp(a->ai_canonname,"127.0.0.1")); freea(a); a=NULL;
    h=hints(AF_INET,AI_NUMERICHOST);
    CHECK("invalid numeric host rejected",wide(L"invalid",L"80",NS_ALL,NULL,&h,&r,NULL,NULL,NULL,NULL)!=0&&!r);
    CHECK("port overflow rejected",wide(L"127.0.0.1",L"65536",NS_ALL,NULL,&h,&r,NULL,NULL,NULL,NULL)!=0&&!r);
    CHECK("provider GUID unsupported",wide(L"127.0.0.1",L"80",NS_ALL,&unknown,&h,&r,NULL,NULL,NULL,NULL)==WSAEOPNOTSUPP);
    CHECK("unsupported namespace rejected",wide(L"127.0.0.1",L"80",9999,NULL,&h,&r,NULL,NULL,NULL,NULL)==WSAEOPNOTSUPP);
    h.ai_flags=0x40000000;
    CHECK("unsupported flags rejected",wide(L"127.0.0.1",L"80",NS_ALL,NULL,&h,&r,NULL,NULL,NULL,NULL)!=0);
    h=hints(AF_INET,AI_NUMERICHOST);
    unreadable=VirtualAlloc(NULL,4096,MEM_RESERVE|MEM_COMMIT,PAGE_NOACCESS);
    CHECK("invalid input returns WSAEFAULT",unreadable&&wide(unreadable,L"80",NS_ALL,NULL,&h,&r,NULL,NULL,NULL,NULL)==WSAEFAULT);
    if(unreadable) VirtualFree(unreadable,0,MEM_RELEASE);
    CHECK("null overlapped result rejected",result(NULL)!=0);
    CHECK("null cancellation handle rejected",cancel(NULL)!=0);
    rc=wide(L"127.0.0.1",L"443",NS_ALL,NULL,&h,&r,&zero,NULL,NULL,NULL);
    CHECK("synchronous zero deadline",rc==WSAETIMEDOUT&&!r);
    rc=wide(L"127.0.0.1",L"443",NS_ALL,NULL,&h,&r,&finite,NULL,NULL,NULL);
    CHECK("synchronous finite deadline",rc==0&&ipv4(r,127,1,443)); freew(r); r=NULL;
    memset(&ov,0,sizeof(ov)); ov.hEvent=CreateEventW(NULL,TRUE,TRUE,NULL);
    rc=wide(L"127.0.0.1",L"443",NS_ALL,NULL,&h,&r,NULL,&ov,NULL,&token);
    CHECK("event submission pending",rc==WSA_IO_PENDING&&token);
    CHECK("event terminal signal",WaitForSingleObject(ov.hEvent,5000)==WAIT_OBJECT_0);
    CHECK("event terminal data",result(&ov)==0&&ipv4(r,127,1,443)); freew(r); r=NULL;
    CHECK("completed token rejected",cancel(&token)==WSA_INVALID_HANDLE); CloseHandle(ov.hEvent);
    memset(&ov,0,sizeof(ov)); cb_event=CreateEventW(NULL,TRUE,FALSE,NULL); cb_count=0;
    rc=wide(L"127.0.0.1",L"443",NS_ALL,NULL,&h,&r,NULL,&ov,completed,&token);
    CHECK("callback submission pending",rc==WSA_IO_PENDING&&token);
    CHECK("callback terminal signal",WaitForSingleObject(cb_event,5000)==WAIT_OBJECT_0);
    CHECK("callback terminal data",cb_error==0&&cb_bytes==0&&cb_ov==&ov&&result(&ov)==0&&ipv4(r,127,1,443)); freew(r);r=NULL;
    Sleep(30); CHECK("callback exactly once",cb_count==1);
    CloseHandle(cb_event);
    memset(&ov,0,sizeof(ov)); ov.hEvent=CreateEventW(NULL,TRUE,FALSE,NULL);
    rc=wide(L"127.0.0.1",L"443",NS_ALL,NULL,&h,&r,&zero,&ov,NULL,&token);
    CHECK("async zero deadline pending",rc==WSA_IO_PENDING);
    CHECK("async zero deadline terminal",WaitForSingleObject(ov.hEvent,5000)==WAIT_OBJECT_0&&result(&ov)==WSAETIMEDOUT&&!r);
    CHECK("expired token rejected",cancel(&token)==WSA_INVALID_HANDLE);
    CloseHandle(ov.hEvent);
    memset(&ov,0,sizeof(ov)); ov.hEvent=CreateEventW(NULL,TRUE,FALSE,NULL);
    memset(&ov2,0,sizeof(ov2)); ov2.hEvent=CreateEventW(NULL,TRUE,FALSE,NULL);
    {
        WCHAR host[16]=L"127.0.0.1", port[16]=L"444"; PADDRINFOEXW r2=NULL;
        rc=wide(host,port,NS_ALL,NULL,&h,&r,NULL,&ov,NULL,&token);
        wcscpy(host,L"127.0.0.2"); wcscpy(port,L"555");
        cr=wide(host,port,NS_ALL,NULL,&h,&r2,NULL,&ov2,NULL,&token2);
        CHECK("independent submissions",rc==WSA_IO_PENDING&&cr==WSA_IO_PENDING&&token!=token2);
        CHECK("first captured inputs",WaitForSingleObject(ov.hEvent,5000)==WAIT_OBJECT_0&&result(&ov)==0&&ipv4(r,127,1,444));
        CHECK("second independent inputs",WaitForSingleObject(ov2.hEvent,5000)==WAIT_OBJECT_0&&result(&ov2)==0&&ipv4(r2,127,2,555));
        freew(r); r=NULL; freew(r2);
    }
    CloseHandle(ov.hEvent); CloseHandle(ov2.hEvent);
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_HIGHEST);
    for(i=0;i<32;i++){
        memset(&ov,0,sizeof(ov)); ov.hEvent=CreateEventW(NULL,TRUE,FALSE,NULL); r=NULL; token=NULL;
        rc=wide(L"127.0.0.1",L"443",NS_ALL,NULL,&h,&r,NULL,&ov,NULL,&token);
        if(rc!=WSA_IO_PENDING||!token) { all=0; CloseHandle(ov.hEvent); continue; }
        if(old&&cancel(&old)!=WSA_INVALID_HANDLE) stale=0;
        cr=cancel(&token);
        if(WaitForSingleObject(ov.hEvent,5000)!=WAIT_OBJECT_0){all=0;break;}
        st=result(&ov);
        if(!cr){won++; if(st!=WSA_E_CANCELLED||r) all=0;}
        else if(cr==WSA_INVALID_HANDLE&&st==0&&ipv4(r,127,1,443)) completed_ok++;
        else all=0;
        if(cancel(&token)!=WSA_INVALID_HANDLE) stale=0;
        if(r) freew(r);
        r=(PADDRINFOEXW)(ULONG_PTR)0x1234; Sleep(5);
        if(r!=(PADDRINFOEXW)(ULONG_PTR)0x1234||result(&ov)!=st) late=0;
        r=NULL; old=token; CloseHandle(ov.hEvent);
    }
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_NORMAL);
    fprintf(out,"INFO cancellation wins=%d completion wins=%d\n",won,completed_ok);
    CHECK("cancellation wins observed",won>0);
    CHECK("one valid terminal race outcome each",all&&won+completed_ok==32);
    CHECK("stale tokens never affect newer operation",stale);
    CHECK("no late result or status overwrite",late);
    freew(NULL); freea(NULL);
    CHECK("WSACleanup",WSACleanup()==0);
done:
    fprintf(out,"SUMMARY pass=%d fail=%d\nCOMPLETE\n",pass,fail); fflush(out); FlushFileBuffers((HANDLE)_get_osfhandle(_fileno(out))); fclose(out);
    return fail?1:0;
}

