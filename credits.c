// ScooterUnlimited. VISE 1.2.1. Experimental FasterMP client build.
// ScooterBros layout based on ACDevkit/Kerosene's scooter_focus.h and
// vpreview.cpp. See LICENSE-Kerosene.txt and LICENSE-VISE.txt.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include "vise.h"

#define PLUGIN_NAME "ScooterUnlimited"
#define PLUGIN_VERSION "0.5.0-fastermp.1"
#define APP 0xbb08193cu
#define PHONE 0xc44a10d7u
#define LIST 0xb05c3242u
#define SERVICE 0x3d4d7e7bu
#define MAX_BYTES (64u*1024u*1024u)

#define BASE_RVA 0xabce178u
#define SIZE_RVA 0xabce1b0u
#define BUILD_STAMP 0x6AF783D4u
#define BUILD_SIZE 184995840u

typedef unsigned char byte_t;
typedef struct { uintptr_t start; size_t len; } Story;
typedef struct { size_t app, screen, phone; uint32_t page; } Focus;
static const vise_host_api_v1 *api;
static vise_handle_t keys, ticks;
static volatile LONG pending;
static vise_str_view_t view(const char *s) { return (vise_str_view_t){s,strlen(s)}; }
static void report(const char *s) {
    char line[300];
    snprintf(line,sizeof line,"[" PLUGIN_NAME "] %s",s);
    api->log(api->ctx,VISE_LOG_INFO,view(line));
}
static void notice(const char *s) {
    report(s);
    if (!api->invoke_native) return;
    vise_native_ctx_v1 n = {0};
    n.size = sizeof n;
    n.arg_count = 7;
    n.args[0] = (uintptr_t)PLUGIN_NAME;
    n.args[1] = (uintptr_t)s;
    n.args[2] = 0x40400000u; // 3.0 seconds
    (void)api->invoke_native(api->ctx,0x56495345484E5431ull,&n);
}
static uint32_t word(const byte_t *p) { uint32_t v; memcpy(&v,p,4); return v; }
static uintptr_t ptrval(const byte_t *p) { uintptr_t v; memcpy(&v,p,8); return v; }
static int inside(Story h, uintptr_t p, size_t n) {
    return !(p & 7) && p >= h.start && n <= h.len && p-h.start <= h.len-n;
}
static int valid_story(Story h) {
    return h.start && !(h.start & 7) && h.len >= 4096 && h.len <= MAX_BYTES &&
           !(h.len & 3) && h.start <= UINTPTR_MAX-h.len;
}
static int same(Story a, Story b) {return a.start == b.start && a.len == b.len;}
// DLL presence identifies the local runtime, not a server connection.
static unsigned runtime_modules(void) {
    return (GetModuleHandleW(L"sixm.dll") ? 1u : 0u) |
           (GetModuleHandleW(L"sixm_host.dll") ? 2u : 0u);
}
static int matched(const vise_target_image_info_v1 *t) {
    return t->base_address && t->base_address <= UINTPTR_MAX-BUILD_SIZE &&
           t->coff_timestamp == BUILD_STAMP && t->image_size == BUILD_SIZE &&
           t->build.len == 7 && t->build.data && !memcmp(t->build.data,"1.0.2.1",7);
}
// Only the current instance of the plugin host. No external process handles.
static int read_local(uintptr_t p, void *out, size_t bytes) {
    SIZE_T n = 0;
    return ReadProcessMemory(GetCurrentProcess(),(const void *)p,out,bytes,&n) && n == bytes;
}
static int story_info(Story *out) {
    vise_target_image_info_v1 t = {0};
    t.size = sizeof t;
    if (api->target_image(api->ctx,&t)!=VISE_OK || !matched(&t)) return 0;
    if (!read_local(t.base_address+BASE_RVA,&out->start,8) ||
        !read_local(t.base_address+SIZE_RVA,&out->len,8) || !valid_story(*out)) return 0;
    uintptr_t p = out->start;
    while (p < out->start+out->len) {
        MEMORY_BASIC_INFORMATION r;
        if (!VirtualQuery((void *)p,&r,sizeof r) || r.State != MEM_COMMIT ||
            (r.Type != MEM_PRIVATE && r.Type != MEM_MAPPED) ||
            (r.Protect != PAGE_READWRITE && r.Protect != PAGE_WRITECOPY)) return 0;
        uintptr_t end = (uintptr_t)r.BaseAddress + r.RegionSize;
        if (end <= p) return 0;
        p = end;
    }
    return 1;
}
static int active(const byte_t *p,uint32_t tag) { return p[8]==1 && word(p+12)==tag; }
static int find_focus(Story h,const byte_t *m,Focus *out) {
    if (!valid_story(h)) return 0;
    int found = 0;
    for (size_t i=0;i<=h.len-0x190;i+=8) {
        const byte_t *a = m+i;
        if (!active(a,APP)) continue;
        uintptr_t phone = ptrval(a+0x180), screen = ptrval(a+0x188);
        if (!inside(h,phone,16) || !inside(h,screen,20)) continue;
        size_t sc = screen-h.start, ph = phone-h.start;
        if (!active(m+ph,PHONE) || !active(m+sc,APP)) continue;
        uint32_t page = word(m+sc+16), record = word(a+0xd0);
        uint64_t model = ptrval(a+0xe8);
        if ((page!=LIST && page!=SERVICE) || !record || record==UINT32_MAX ||
            !model || model==UINT64_MAX) continue;
        if (page==LIST) {
            uintptr_t list = ptrval(a+0xc0);
            if (!inside(h,list,20) || word(a+0x114)>2) continue;
            uint32_t count = word(m+(list-h.start)+16);
            if (count>1024 || word(a+0x118)>=count) continue;
        }
        if (found) return 0;
        *out = (Focus){i,sc,ph,page};
        found = 1;
    }
    return found;
}

// Script references point at the 8-byte type pointer before the payload.
// The UI takes its provider at payload +0x48. See README for source evidence.
enum { HEADER=8, PROVIDER=HEADER+0x48, BACKING=HEADER+0x20,
       MEMBERSHIP=HEADER+0x100, DAY=HEADER+0x104, SPENT=HEADER+0x108,
       OWNER=HEADER+0x10, INTERVAL_MS=100, STABLE_MS=150 };
typedef struct { uint64_t id; uint32_t module, index; uint16_t size; } Type;
static const Type controller={0xfb1f181fbeeb1c6dULL,0x17ca1d94,0x17e2,464};
static const Type manager={0x2051f5e3c2e1b958ULL,0x0e8e47d1,0x375,784};
static const Type record={0x56363ce79c66fa4cULL,0x0e8e47d1,0x96b,24};
typedef struct {
    uintptr_t object,cls,copy,copy_cls;
    uint32_t member,day,used,saved;
} State;
typedef struct {
    Story heap;
    State current;
    ULONGLONG next, since;
    unsigned active, stable, retries, refunds, modules;
} Session;
static Session session;
static int type_is(uintptr_t p,Type type) {
    byte_t desc[0x72];
    if(p<0x10000 || (p&7) || p>UINTPTR_MAX-sizeof desc ||
       !read_local(p,desc,sizeof desc))return 0;
    uint16_t size;
    memcpy(&size,desc+0x70,2);
    uintptr_t prog=ptrval(desc+0x50);
    uint32_t module=0;
    return ptrval(desc+0x10)==type.id && word(desc+0x1c)==type.index &&
           size==type.size && !(prog&7) && prog>=0x10000 && prog<=UINTPTR_MAX-0x14 &&
           read_local(prog+0x10,&module,4) && module==type.module;
}
typedef enum { OK, BAD_OBJECT, BAD_MANAGER, BAD_COPY, BAD_LINK, BAD_PAIR,
               NOT_PREMIUM, OUT_OF_RANGE, BUSY } Result;
static const char *const reasons[]={"ok","object","manager_type","record_type",
        "owner","mirror","premium_inactive","range","different_counts"};
static Result inspect(Story h,uintptr_t p,State *dst){
    byte_t live[SPENT+4], copy[32];
    if(!inside(h,p,HEADER+manager.size) || !read_local(p,live,sizeof live))return BAD_OBJECT;
    if(!type_is(ptrval(live),manager))return BAD_MANAGER;
    uintptr_t b=ptrval(live+BACKING);
    if(!inside(h,b,sizeof copy) || (b<p+HEADER+manager.size && p<b+sizeof copy) ||
       !read_local(b,copy,sizeof copy) || !type_is(ptrval(copy),record))return BAD_COPY;
    if(ptrval(copy+OWNER)!=p)return BAD_LINK;
    State s={p,ptrval(live),b,ptrval(copy),word(live+MEMBERSHIP),word(live+DAY),
             word(live+SPENT), word(copy+HEADER+8)};
    if(!s.member)return NOT_PREMIUM;
    if(s.member!=word(copy+HEADER)||s.day!=word(copy+HEADER+4))return BAD_PAIR;
    if(s.used>5||s.saved>5||(s.used && !s.day))return OUT_OF_RANGE;
    // Our only permitted divergence is a zero in the live counter.
    if(s.used && s.used!=s.saved)return BUSY;
    *dst=s;
    return OK;
}
static int equal_state(State a, State b){
    return a.object==b.object && a.cls==b.cls && a.copy==b.copy &&
           a.copy_cls==b.copy_cls && a.member==b.member && a.day==b.day &&
           a.used==b.used && a.saved==b.saved;
}
static void stop_session(const char *why){
    session=(Session){0};
    notice(why);
}
static void refused(Result r){
    char msg[140];
    snprintf(msg,sizeof msg,"Inactif. Controle refuse (%s).",reasons[r]);
    stop_session(msg);
}
static void begin(ULONGLONG now,unsigned modules){
    Story h={0},after={0}; Focus f={0};
    if(!story_info(&h)){stop_session("Inactif. Version ou mode incompatible.");return;}
    byte_t *m=malloc(h.len);
    if(!m){stop_session("Inactif. Memoire insuffisante.");return;}
    int ok=read_local(h.start,m,h.len)&&find_focus(h,m,&f);
    uintptr_t cls=ok?ptrval(m+f.app):0, p=ok?ptrval(m+f.app+PROVIDER):0;
    SecureZeroMemory(m,h.len);
    free(m);
    if(!ok){stop_session("Ouvre Scooter Bros, selectionne une voiture puis appuie sur F10.");return;}
    if(!type_is(cls,controller)){stop_session("Inactif. Type du menu non reconnu.");return;}
    State s;
    Result r=inspect(h,p,&s);
    if(r!=OK){refused(r);return;}
    byte_t c[0x190],u[20];
    if(!story_info(&after)||!same(h,after)||!read_local(h.start+f.app,c,sizeof c)||
       !read_local(h.start+f.screen,u,sizeof u)||!active(c,APP)||!active(u,APP)||
       ptrval(c)!=cls || ptrval(c+PROVIDER)!=p || ptrval(c+0x188)!=h.start+f.screen ||
       ptrval(c+0x180)!=h.start+f.phone || word(u+16)!=f.page){
        stop_session("Inactif. Menu modifie pendant la verification.");return;
    }
    if(runtime_modules()!=modules){
        stop_session("Inactif. Chargement en cours. Reessaie avec F10.");return;
    }
    session=(Session){.heap=h,.current=s,.next=now+INTERVAL_MS,.since=now,
                      .active=1,.modules=modules};
    char msg[125];
    snprintf(msg,sizeof msg,"Actif. %sCredits utilises : %u. F10 pour arreter.",
             modules ? "FasterMP (local). " : "",s.used);
    notice(msg);
}

// A collection can move both objects. Search only for the already identified
// class pointer, require a unique pair and allow no write on this tick.
static int relocated(Story h,State old,State *dst){
    byte_t chunk[32768];
    unsigned found=0;
    for(size_t i=0;i<h.len;i+=sizeof chunk){
        size_t len=h.len-i<sizeof chunk?h.len-i:sizeof chunk;
        if(!read_local(h.start+i,chunk,len))return 0;
        for(size_t j=0;j+8<=len;j+=8){
            if(ptrval(chunk+j)!=old.cls)continue;
            State s;
            if(inspect(h,h.start+i+j,&s)!=OK || s.copy_cls!=old.copy_cls ||
               s.member!=old.member)continue;
            if(++found>1)return 0;
            *dst=s;
        }
    }
    return found==1;
}
static int refund(Story h,State s){
    // Original story tick only. Compare the complete pair once more just
    // before a single conditional, aligned 32-bit update.
    Story check={0};State pre,post;
    if(!s.used||s.used!=s.saved||!story_info(&check)||!same(h,check)||
       inspect(h,s.object,&pre)!=OK || !equal_state(s,pre) ||
       runtime_modules()!=session.modules)return 0;
    volatile LONG *counter=(volatile LONG *)(s.object+SPENT);
    if(InterlockedCompareExchange(counter,0,(LONG)s.used)!=(LONG)s.used)return 0;
    s.used=0;
    if(inspect(h,s.object,&post)!=OK||!equal_state(s,post))return -1;
    return 1;
}
static void update(ULONGLONG now){
    Story h={0};State s;
    session.next=now+INTERVAL_MS;
    if(runtime_modules()!=session.modules||!story_info(&h)||!same(h,session.heap)){
        stop_session("Arret. Contexte de partie modifie.");return;
    }
    State old=session.current;
    Result r=inspect(h,old.object,&s);
    if(r!=OK){
        session.stable=0;session.since=now;
        if(++session.retries<3)return;
        if((r==BAD_OBJECT||r==BAD_MANAGER||r==BAD_LINK||r==BAD_COPY) &&
           relocated(h,old,&s)){
            session.current=s;session.retries=0;report("Paire retrouvee apres deplacement.");return;
        }
        refused(r);return;
    }
    session.retries=0;
    if(old.member!=s.member || old.cls!=s.cls || old.copy_cls!=s.copy_cls){
        stop_session("Arret. Objet de service modifie.");return;
    }
    if(!equal_state(old,s)){
        session.current=s;session.since=now;session.stable=0;return;
    }
    if(!s.used || ++session.stable<2 || now-session.since<STABLE_MS)return;
    int rc=refund(h,s);
    if(rc<=0){
        stop_session(rc?"Arret. Ecriture effectuee mais relecture non confirmee.":
                        "Arret. Etat modifie avant la remise a zero.");return;
    }
    char msg[120];session.current.used=0;session.stable=0;
    snprintf(msg,sizeof msg,"Recharge %u confirmee. Compteur actif %u -> 0, copie %u.",
             ++session.refunds,s.used,s.saved);
    report(msg);
    if(session.refunds==1)notice("Recharge confirmee. Rouvre Scooter Bros pour actualiser le solde.");
}
static void VISE_CALL key(void *u,uint32_t vk,int32_t down,uint32_t mods){
    (void)u;
    // Zero means no keypress. Bind each request to the runtime at key-down.
    if(vk==VK_F10 && down && !mods)InterlockedExchange(&pending,(LONG)runtime_modules()+1);
}
static void VISE_CALL tick(void *u,double dt){
    (void)u;(void)dt;
    LONG toggle=InterlockedExchange(&pending,0);
    if(!toggle&&!session.active)return;
    ULONGLONG now=GetTickCount64();
    if(toggle){
        if(session.active)stop_session("Recharge automatique desactivee.");
        else if((unsigned)(toggle-1)==runtime_modules())begin(now,(unsigned)(toggle-1));
        else notice("Inactif. Chargement en cours. Reessaie avec F10.");
    }else if(now>=session.next)update(now);
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1 *host,vise_plugin_info_v1 *info){
    if(!vise_host_compatible(host))return VISE_ERR_ABI_MISMATCH;
    if(!info||!host->register_tick||!host->register_key||!host->unregister_tick||
       !host->unregister_key||!host->log||!host->target_image)return VISE_ERR_INVALID_ARG;
    if(api)return VISE_ERR_ALREADY_REGISTERED;
    *info=(vise_plugin_info_v1){sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,
        view(PLUGIN_NAME),view(PLUGIN_VERSION),view("Codex")};
    api=host;
    vise_status_t rc=host->register_tick(host->ctx,tick,NULL,&ticks);
    if(rc!=VISE_OK){api=NULL;return rc;}
    rc=host->register_key(host->ctx,key,NULL,&keys);
    if(rc!=VISE_OK){host->unregister_tick(host->ctx,ticks);api=NULL;return rc;}
    report(PLUGIN_VERSION " client experimental. Desactive au demarrage. F10 depuis Scooter Bros.");
    return VISE_OK;
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1 *host){
    if(!api||api!=host)return;
    host->unregister_key(host->ctx,keys);
    host->unregister_tick(host->ctx,ticks);
    InterlockedExchange(&pending,0);
    session=(Session){0};
    api=NULL;
}
