#include <winsock2.h>
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <wininet.h>
#define PORT 47811
static const char *html; static DWORD htmlLen;
static char cachePath[MAX_PATH], tmpPath[MAX_PATH];
#define APP_URL "https://raw.githubusercontent.com/isaacochoa529-boop/idk/llama-chat/llama-chat/app.html"

static int verOf(const char *b, DWORD n){ /* finds "APP_VERSION = N" */
  const char *k="APP_VERSION = "; size_t kl=strlen(k);
  for(DWORD i=0;i+kl<n;i++) if(!memcmp(b+i,k,kl)) return atoi(b+i+kl);
  return 0;
}
static char *readFile(const char *p, DWORD *n){
  HANDLE f=CreateFileA(p,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0); if(f==INVALID_HANDLE_VALUE) return 0;
  DWORD sz=GetFileSize(f,0); char *b=malloc(sz+1); DWORD got=0; ReadFile(f,b,sz,&got,0); CloseHandle(f); *n=got; return b;
}
/* serve whichever copy is newer: the one built into the exe, or the downloaded update */
static const char *page(DWORD *n, int *own){
  DWORD cn; char *c=readFile(cachePath,&cn);
  if(c && verOf(c,cn)>verOf(html,htmlLen)){ *n=cn; *own=1; return c; }
  free(c); *n=htmlLen; *own=0; return html;
}
static int doUpdate(void){
  HINTERNET in=InternetOpenA("LlamaChat",INTERNET_OPEN_TYPE_PRECONFIG,0,0,0); if(!in) return 0;
  HINTERNET u=InternetOpenUrlA(in,APP_URL,0,0,INTERNET_FLAG_RELOAD|INTERNET_FLAG_NO_CACHE_WRITE|INTERNET_FLAG_SECURE,0);
  int ok=0; if(u){
    DWORD cap=1<<20,len=0,got; char *b=malloc(cap);
    while(InternetReadFile(u,b+len,cap-len,&got)&&got){ len+=got; if(len==cap){ if(cap>=(8<<20)) break; cap*=2; b=realloc(b,cap);} }
    DWORD code=0,cl=sizeof code; HttpQueryInfoA(u,HTTP_QUERY_STATUS_CODE|HTTP_QUERY_FLAG_NUMBER,&code,&cl,0);
    if(code==200 && len>1000 && len<cap && verOf(b,len)>0){
      HANDLE f=CreateFileA(tmpPath,GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);
      if(f!=INVALID_HANDLE_VALUE){ DWORD w; ok=WriteFile(f,b,len,&w,0)&&w==len; CloseHandle(f);
        if(ok) ok=MoveFileExA(tmpPath,cachePath,MOVEFILE_REPLACE_EXISTING); }
    }
    free(b); InternetCloseHandle(u);
  }
  InternetCloseHandle(in); return ok;
}

static volatile DWORD lastSeen;
/* quit once the app window has gone quiet for 3 minutes (the page pings every 20s) */
static DWORD WINAPI watchdog(LPVOID x){ for(;;){ Sleep(5000); if(GetTickCount()-lastSeen>180000) ExitProcess(0); } return 0; }

static int findEdge(char *out){
  const char *envs[]={"ProgramFiles(x86)","ProgramFiles","LOCALAPPDATA"}; char base[MAX_PATH];
  for(int i=0;i<3;i++){ if(!GetEnvironmentVariableA(envs[i],base,MAX_PATH)) continue;
    snprintf(out,MAX_PATH,"%s\\Microsoft\\Edge\\Application\\msedge.exe",base);
    if(GetFileAttributesA(out)!=INVALID_FILE_ATTRIBUTES) return 1; }
  return 0;
}

static void launch(void){
  char edge[MAX_PATH], data[MAX_PATH], cmd[2048];
  if(!findEdge(edge)){ MessageBoxA(0,"Microsoft Edge was not found, and Llama Chat needs it to open its window.","Llama Chat",MB_ICONERROR); ExitProcess(1); }
  SHGetFolderPathA(0,CSIDL_LOCAL_APPDATA,0,0,data); strcat(data,"\\LlamaChat"); CreateDirectoryA(data,0);
  snprintf(cmd,sizeof cmd,"\"%s\" --app=http://127.0.0.1:%d/ --user-data-dir=\"%s\\profile\" --no-first-run --no-default-browser-check --window-size=1100,800",edge,PORT,data);
  STARTUPINFOA si={sizeof si}; PROCESS_INFORMATION pi;
  if(!CreateProcessA(0,cmd,0,0,FALSE,0,0,0,&si,&pi)){ MessageBoxA(0,"Could not open the Llama Chat window.","Llama Chat",MB_ICONERROR); ExitProcess(1); }
  CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE p, LPSTR c, int n){
  HRSRC r=FindResourceA(0,MAKEINTRESOURCEA(101),(LPCSTR)RT_RCDATA);
  html=LockResource(LoadResource(0,r)); htmlLen=SizeofResource(0,r);
  SHGetFolderPathA(0,CSIDL_LOCAL_APPDATA,0,0,cachePath); strcat(cachePath,"\\LlamaChat"); CreateDirectoryA(cachePath,0);
  strcpy(tmpPath,cachePath); strcat(tmpPath,"\\app.html.tmp"); strcat(cachePath,"\\app.html");
  WSADATA w; WSAStartup(MAKEWORD(2,2),&w);
  SOCKET s=socket(AF_INET,SOCK_STREAM,0);
  struct sockaddr_in a={0}; a.sin_family=AF_INET; a.sin_port=htons(PORT); a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
  if(bind(s,(struct sockaddr*)&a,sizeof a)!=0){ launch(); return 0; } /* already running: just open another window */
  listen(s,16);
  lastSeen=GetTickCount(); launch(); CreateThread(0,0,watchdog,0,0,0);
  for(;;){
    SOCKET cl=accept(s,0,0); if(cl==INVALID_SOCKET) continue;
    char buf[4096]; int got=recv(cl,buf,sizeof buf-1,0);
    if(got>0){ buf[got]=0; lastSeen=GetTickCount();
      char hdr[256]; int hl;
      if(!strncmp(buf,"POST /update",12)){
        int ok=doUpdate();
        hl=snprintf(hdr,sizeof hdr,"HTTP/1.1 %s\r\nContent-Length: 0\r\nConnection: close\r\n\r\n",ok?"200 OK":"500 Error");
        send(cl,hdr,hl,0);
      } else if(!strncmp(buf,"GET / ",6) || !strncmp(buf,"GET /?",6)){
        DWORD n; int own; const char *pg=page(&n,&own);
        hl=snprintf(hdr,sizeof hdr,"HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: %lu\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n",(unsigned long)n);
        send(cl,hdr,hl,0);
        DWORD sent=0; while(sent<n){ int k=send(cl,pg+sent,n-sent,0); if(k<=0) break; sent+=k; }
        if(own) free((void*)pg);
      } else if(!strncmp(buf,"GET /ping",9)){
        hl=snprintf(hdr,sizeof hdr,"HTTP/1.1 204 No Content\r\nConnection: close\r\n\r\n");
        send(cl,hdr,hl,0);
      } else {
        hl=snprintf(hdr,sizeof hdr,"HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
        send(cl,hdr,hl,0);
      }
    }
    shutdown(cl,SD_SEND); closesocket(cl);
  }
}
