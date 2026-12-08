#ifndef BUTTERFLY_MAIL_NOTICE_H
#define BUTTERFLY_MAIL_NOTICE_H

#include <wincrypt.h>

#define MAIL_CONFIG_ID "mail-settings"
#define MAIL_QUEUE_LIMIT 8u
#define MAIL_SEEN_LIMIT 256u
#define MAIL_TIMEOUT_MS 30000u
#define MAIL_CIPHER_CAP 2049u
#define MAIL_REPORT_MIN_MINUTES 5u
#define MAIL_REPORT_MAX_MINUTES 1440u
#define MAIL_REPORT_DEFAULT_MINUTES 30u

typedef struct MailSettings {
    int enabled, notify_pause, report_enabled;
    uint32_t report_minutes;
    char sender[128], recipient[128], code[32];
} MailSettings;
typedef struct MailKey {
    uint64_t server_uid, unit_uid;
    int32_t config, map;
} MailKey;
typedef struct MailEvent {
    MailKey key;
    uint32_t protection, point;
    double position[3];
    SYSTEMTIME time;
    char name[160];
    int test, pause, report, state, route_reason;
    char detail[256];
} MailEvent;
enum { MAIL_IDLE, MAIL_QUEUED, MAIL_SENDING, MAIL_SENT, MAIL_INVALID,
       MAIL_LAUNCH_FAILED, MAIL_SEND_FAILED, MAIL_TIMEOUT, MAIL_FULL, MAIL_CANCELLED };
typedef struct MailState {
    MailSettings settings;
    uint64_t revision, saved_revision;
    int result, save_error, restore_error, active;
    unsigned count, seen_count, sent, failed;
    MailEvent queue[MAIL_QUEUE_LIMIT];
    MailKey seen[MAIL_SEEN_LIMIT];
} MailState;
typedef struct MailProcess {
    HANDLE handle;
    uint64_t started_ms, revision;
} MailProcess;

static int mail_alnum(unsigned char ch) {
    return (ch>='a' && ch<='z') || (ch>='A' && ch<='Z') || (ch>='0' && ch<='9');
}
/* Single plain ASCII address: display names, lists and control characters are not accepted. */
static int mail_address(const char *s,int qq) {
    size_t n=strlen(s);const char *at=strchr(s,'@');
    if(n<5 || n>=128 || !at || at==s || at-s>64 || strchr(at+1,'@'))return 0;
    if(s[0]=='.' || at[-1]=='.' || strstr(s,".."))return 0;
    for(const char *p=s;p<at;++p)if(!mail_alnum((unsigned char)*p) && !strchr("._+-",*p))return 0;
    const char *label=at+1;int dot=0;
    for(const char *p=label;;++p) {
        if(*p=='.' || !*p) {
            if(p==label || p-label>63 || label[0]=='-' || p[-1]=='-')return 0;
            if(!*p)break;
            dot=1;label=p+1;
        } else if(!mail_alnum((unsigned char)*p) && *p!='-')return 0;
    }
    return dot && (!qq || !_stricmp(at,"@qq.com") || !_stricmp(at,"@vip.qq.com") || !_stricmp(at,"@foxmail.com"));
}
static int mail_valid(const MailSettings *s,int require_complete) {
    if((s->enabled!=0 && s->enabled!=1) || (s->notify_pause!=0 && s->notify_pause!=1) ||
       (s->report_enabled!=0 && s->report_enabled!=1))return 0;
    if(s->report_minutes && (s->report_minutes<MAIL_REPORT_MIN_MINUTES || s->report_minutes>MAIL_REPORT_MAX_MINUTES))return 0;
    int sender_needed=require_complete || s->enabled || s->notify_pause || s->report_enabled;
    if((s->sender[0] || sender_needed) && !mail_address(s->sender,1))return 0;
    if(s->recipient[0] && !mail_address(s->recipient,0))return 0;
    size_t n=strlen(s->code);
    if((n || sender_needed) && n!=16)return 0;
    for(size_t i=0;i<n;++i)if(!mail_alnum((unsigned char)s->code[i]))return 0;
    return 1;
}
static uint32_t mail_report_minutes(const MailSettings *s) {
    return s->report_minutes>=MAIL_REPORT_MIN_MINUTES && s->report_minutes<=MAIL_REPORT_MAX_MINUTES ?
        s->report_minutes : MAIL_REPORT_DEFAULT_MINUTES;
}
/* 1: this interval is due and the next one is armed; 0: disable, arm, or wait.
 * The timer advances before the attempt, so one interval is one attempt and a failure never retries early. */
static int mail_report_tick(uint64_t *next,int enabled,uint32_t minutes,uint64_t now) {
    if(!enabled) {*next=0;return 0;}
    if(minutes<MAIL_REPORT_MIN_MINUTES || minutes>MAIL_REPORT_MAX_MINUTES)return 0;
    uint64_t span=(uint64_t)minutes*60000u;
    if(!*next) {*next=now+span;return 0;}
    if(now<*next)return 0;
    *next=now+span;return 1;
}
static size_t mail_hex(const void *raw,size_t n,char *out,size_t cap) {
    const unsigned char *bytes=(const unsigned char*)raw;static const char digits[]="0123456789abcdef";
    if(n>(cap-1)/2)return 0;
    for(size_t i=0;i<n;++i){out[i*2]=digits[bytes[i]>>4];out[i*2+1]=digits[bytes[i]&15];}
    out[n*2]=0;return n*2;
}
static int mail_unhex(const char *s,unsigned char *out,size_t cap,size_t *size) {
    size_t n=strlen(s);if(n%2 || n/2>cap)return 0;
    for(size_t i=0;i<n;++i) {
        unsigned char ch=(unsigned char)s[i];int v=ch>='0'&&ch<='9'?ch-'0':ch>='a'&&ch<='f'?ch-'a'+10:ch>='A'&&ch<='F'?ch-'A'+10:-1;
        if(v<0)return 0;
        if(i%2)out[i/2]|=(unsigned char)v;else out[i/2]=(unsigned char)(v<<4);
    }
    *size=n/2;return 1;
}
/* Windows user-bound DPAPI; no additional runtime or plaintext credential file. */
static int mail_cipher(int encrypt,const char *input,char *out,size_t cap) {
    if(!cap)return 0;
    out[0]=0;if(!input[0])return 1;
    unsigned char bytes[1024]={0};size_t size=0;int good=0;
    if(encrypt){size=strlen(input);if(size>31)return 0;memcpy(bytes,input,size);}
    else if(!mail_unhex(input,bytes,sizeof(bytes),&size))return 0;
    HMODULE crypt=LoadLibraryExW(L"crypt32.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!crypt){SecureZeroMemory(bytes,sizeof(bytes));return 0;}
    DATA_BLOB in={(DWORD)size,bytes},result={0};
    if(encrypt) {
        typedef BOOL (WINAPI *ProtectFn)(DATA_BLOB*,LPCWSTR,DATA_BLOB*,PVOID,CRYPTPROTECT_PROMPTSTRUCT*,DWORD,DATA_BLOB*);
        ProtectFn fn=(ProtectFn)(void*)GetProcAddress(crypt,"CryptProtectData");
        if(fn && fn(&in,L"ButterflySweep QQ SMTP",NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,&result))
            good=mail_hex(result.pbData,result.cbData,out,cap)!=0;
    } else {
        typedef BOOL (WINAPI *UnprotectFn)(DATA_BLOB*,LPWSTR*,DATA_BLOB*,PVOID,CRYPTPROTECT_PROMPTSTRUCT*,DWORD,DATA_BLOB*);
        UnprotectFn fn=(UnprotectFn)(void*)GetProcAddress(crypt,"CryptUnprotectData");
        if(fn && fn(&in,NULL,NULL,NULL,NULL,CRYPTPROTECT_UI_FORBIDDEN,&result) && result.cbData<cap &&
           !memchr(result.pbData,0,result.cbData)) {
            memcpy(out,result.pbData,result.cbData);out[result.cbData]=0;good=1;
        }
    }
    if(result.pbData){SecureZeroMemory(result.pbData,result.cbData);LocalFree(result.pbData);}
    SecureZeroMemory(bytes,sizeof(bytes));FreeLibrary(crypt);return good;
}
static int mail_same_key(const MailKey *a,const MailKey *b) {
    if(a->config!=b->config || a->map!=b->map)return 0;
    if(a->server_uid || b->server_uid)return a->server_uid && a->server_uid==b->server_uid;
    return a->unit_uid && a->unit_uid==b->unit_uid;
}
/* Caller holds the short value lock; no allocation, file access or network work. */
static int mail_enqueue(MailState *m,const MailEvent *event) {
    int dedupe=!event->test && !event->pause && !event->report;
    if(event->pause) {
        if(!m->settings.notify_pause)return 0;
    } else if(event->report) {
        if(!m->settings.report_enabled)return 0;
    } else if(!event->test) {
        if(!m->settings.enabled || (!event->key.server_uid && !event->key.unit_uid))return 0;
        for(unsigned i=0;i<m->seen_count;++i)if(mail_same_key(&m->seen[i],&event->key))return 0;
    }
    if(m->count==MAIL_QUEUE_LIMIT || (dedupe && m->seen_count==MAIL_SEEN_LIMIT)) {
        m->result=MAIL_FULL;return 0;
    }
    m->queue[m->count++]=*event;
    /* ponytail: 256 identities per plugin session; persist this ledger if cross-reload dedup is needed. */
    if(dedupe)m->seen[m->seen_count++]=event->key;
    m->result=MAIL_QUEUED;return 1;
}
static size_t mail_payload(const MailSettings *s,const char *subject,const char *body,char *out,size_t cap) {
    char subject_hex[1025],body_hex[4097];
    if(!mail_valid(s,1) || !mail_hex(subject,strlen(subject),subject_hex,sizeof(subject_hex)) ||
       !mail_hex(body,strlen(body),body_hex,sizeof(body_hex)))return 0;
    int n=_snprintf(out,cap,"{\"sender\":\"%s\",\"recipient\":\"%s\",\"code\":\"%s\",\"subjectHex\":\"%s\",\"bodyHex\":\"%s\"}",
        s->sender,s->recipient[0]?s->recipient:s->sender,s->code,subject_hex,body_hex);
    return n>0 && (size_t)n<cap?(size_t)n:0;
}
/* Worker only. The fixed script is code; all user data travels through a private stdin pipe. */
static int mail_launch(MailProcess *job,const wchar_t *encoded_script,const char *payload,size_t size,uint64_t revision) {
    wchar_t exe[MAX_PATH],command[16000];
    UINT length=GetSystemDirectoryW(exe,MAX_PATH);
    if(!length || length+45>=MAX_PATH || size>8192)return 0;
    wcscat(exe,L"\\WindowsPowerShell\\v1.0\\powershell.exe");
    int n=_snwprintf(command,COUNT_OF(command),L"\"%ls\" -NoLogo -NoProfile -NonInteractive -EncodedCommand %ls",exe,encoded_script);
    if(n<0 || (size_t)n>=COUNT_OF(command))return 0;
    SECURITY_ATTRIBUTES security={sizeof(security),NULL,TRUE};
    HANDLE read_pipe=NULL,write_pipe=NULL,null_output=INVALID_HANDLE_VALUE;
    STARTUPINFOEXW startup={0};startup.StartupInfo.cb=sizeof(startup);
    PROCESS_INFORMATION process={0};SIZE_T bytes=0;int good=0,attributes_ready=0;
    if(!CreatePipe(&read_pipe,&write_pipe,&security,8192) || !SetHandleInformation(write_pipe,HANDLE_FLAG_INHERIT,0))goto cleanup;
    null_output=CreateFileW(L"NUL",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&security,OPEN_EXISTING,0,NULL);
    if(null_output==INVALID_HANDLE_VALUE)goto cleanup;
    InitializeProcThreadAttributeList(NULL,1,0,&bytes);
    startup.lpAttributeList=(LPPROC_THREAD_ATTRIBUTE_LIST)HeapAlloc(GetProcessHeap(),0,bytes);
    if(!startup.lpAttributeList || !InitializeProcThreadAttributeList(startup.lpAttributeList,1,0,&bytes))goto cleanup;
    attributes_ready=1;HANDLE inherited[]={read_pipe,null_output};
    if(!UpdateProcThreadAttribute(startup.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,inherited,sizeof(inherited),NULL,NULL))goto cleanup;
    startup.StartupInfo.dwFlags=STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput=read_pipe;startup.StartupInfo.hStdOutput=startup.StartupInfo.hStdError=null_output;
    if(!CreateProcessW(exe,command,NULL,NULL,TRUE,CREATE_NO_WINDOW|EXTENDED_STARTUPINFO_PRESENT,NULL,NULL,&startup.StartupInfo,&process))goto cleanup;
    DWORD written=0;good=WriteFile(write_pipe,payload,(DWORD)size,&written,NULL) && written==size;
    if(good){job->handle=process.hProcess;job->started_ms=GetTickCount64();job->revision=revision;}
    else {TerminateProcess(process.hProcess,1);CloseHandle(process.hProcess);}
    CloseHandle(process.hThread);
cleanup:
    if(attributes_ready)DeleteProcThreadAttributeList(startup.lpAttributeList);
    if(startup.lpAttributeList)HeapFree(GetProcessHeap(),0,startup.lpAttributeList);
    if(read_pipe)CloseHandle(read_pipe);
    if(write_pipe)CloseHandle(write_pipe);
    if(null_output!=INVALID_HANDLE_VALUE)CloseHandle(null_output);
    return good;
}
static void mail_abort(MailProcess *job) {
    if(job->handle){TerminateProcess(job->handle,1);CloseHandle(job->handle);job->handle=NULL;}
}
static int mail_poll(MailProcess *job,uint64_t now) {
    DWORD code=0;
    if(WaitForSingleObject(job->handle,0)==WAIT_OBJECT_0) {
        int good=GetExitCodeProcess(job->handle,&code) && !code;
        CloseHandle(job->handle);job->handle=NULL;return good?MAIL_SENT:MAIL_SEND_FAILED;
    }
    if(now-job->started_ms>=MAIL_TIMEOUT_MS){mail_abort(job);return MAIL_TIMEOUT;}
    return MAIL_SENDING;
}
#endif
