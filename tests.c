// Compile the production implementation against a synthetic VISE host.
#include "credits.c"
#include <assert.h>
static byte_t *img, *heap;
static size_t bytes=8192;
static int logged, registered, key_ok=1;
static int image_requests, activations, context_stops;
static vise_tick_fn run;
static vise_key_fn press;
static void VISE_CALL message(void *c,vise_log_level_t level,vise_str_view_t s){
    (void)c;(void)level;
    const char prefix[] = "[ScooterUnlimited] ";
    assert(s.len<300 && s.len >= sizeof(prefix)-1);
    assert(!memcmp(s.data, prefix, sizeof(prefix)-1));
    const char *body = s.data + sizeof(prefix)-1;
    size_t remaining = s.len - (sizeof(prefix)-1);
    static const char active[] = "Actif.";
    static const char stopped[] = "Arret. Contexte de partie modifie.";
    if(remaining >= sizeof(active)-1 && !memcmp(body,active,sizeof(active)-1)) activations++;
    if(remaining >= sizeof(stopped)-1 && !memcmp(body,stopped,sizeof(stopped)-1)) context_stops++;
    printf("%.*s\n",(int)s.len,s.data);logged++;
}
static vise_status_t VISE_CALL image(void *c,vise_target_image_info_v1 *out){
    (void)c;
    image_requests++;
    *out=(vise_target_image_info_v1){sizeof(*out),BUILD_STAMP,(uintptr_t)img,BUILD_SIZE,view("1.0.2.1")};
    return VISE_OK;
}
static vise_status_t VISE_CALL addtick(void *c,vise_tick_fn fn,void *u,vise_handle_t *t){
    (void)c;(void)u;run=fn;t->id=1;registered++;return VISE_OK;
}
static vise_status_t VISE_CALL addkey(void *c,vise_key_fn fn,void *u,vise_handle_t *t){
    (void)c;(void)u;
    if(!key_ok)return VISE_ERR_NOT_SUPPORTED;
    press=fn;t->id=2;registered++;return VISE_OK;
}
static vise_status_t VISE_CALL remove_cb(void *c,vise_handle_t t){
    (void)c;assert(t.id==1||t.id==2);registered--;return VISE_OK;
}
static void put32(size_t off,uint32_t v){memcpy(heap+off,&v,4);}
static void putptr(size_t off,size_t target){uintptr_t p=(uintptr_t)heap+target;memcpy(heap+off,&p,8);}

enum { APP_POS=0, SCREEN=512, PHONE_POS=768, LIST_POS=1024,
       LIVE=1280, MIRROR=2240, MOVED=2600, MOVED_COPY=3512,
       CONTROLLER_TYPE=6000, SERVICE_TYPE=6256, COPY_TYPE=6512 };
static void descriptor(size_t off, Type t){
    memcpy(heap+off+16,&t.id,8);
    put32(off+28,t.index);putptr(off+80,off+128);put32(off+144,t.module);
    memcpy(heap+off+112,&t.size,2);
}
static void pair(size_t p,size_t b,unsigned n){
    putptr(p,SERVICE_TYPE);putptr(b,COPY_TYPE);putptr(p+0x28,b);putptr(b+0x18,p);
    put32(p+0x108,1700000100);put32(b+8,1700000100);
    put32(p+0x10c,1700006400);put32(b+12,1700006400);
    put32(p+0x110,n);put32(b+16,n);
}
static void populate(unsigned used){
    memset(heap,0,bytes);
    memcpy(img+BASE_RVA,&heap,8);memcpy(img+SIZE_RVA,&bytes,8);
    heap[8]=heap[SCREEN+8]=heap[PHONE_POS+8]=1;
    put32(12,APP);put32(SCREEN+12,APP);put32(PHONE_POS+12,PHONE);put32(SCREEN+16,SERVICE);
    putptr(0x180,PHONE_POS);putptr(0x188,SCREEN);putptr(0xc0,LIST_POS);
    put32(LIST_POS+16,1);put32(0xd0,123);put32(0xe8,45);
    descriptor(CONTROLLER_TYPE,controller);descriptor(SERVICE_TYPE,manager);
    descriptor(COPY_TYPE,record);putptr(APP_POS,CONTROLLER_TYPE);
    putptr(0x50,LIVE);pair(LIVE,MIRROR,used);
}
static void toggle(void){press(NULL,VK_F10,1,0);run(NULL,0);}
static void advance(unsigned n){
    for(unsigned i=0;i<n&&session.active;i++)update(session.next);
}
static byte_t expected[8192];
static void snapshot(void){memcpy(expected,heap,bytes);}
static void assert_only(size_t off){
    if(off)memset(expected+off,0,4);
    assert(!memcmp(expected,heap,bytes));
}
static void reject_now(void){
    snapshot();toggle();advance(4);assert(!session.active);assert_only(0);
}

// Only use the locally built, entry-point-free markers in the isolated suite.
static HMODULE markers[2];
static void load_markers(unsigned mask){
    static const wchar_t *paths[] = {L".\\sixm.dll", L".\\sixm_host.dll"};
    assert((runtime_modules() & ~mask)==0);
    for(unsigned i=0;i<2;i++){
        if(!(mask & (1u<<i)) || markers[i]) continue;
        wchar_t path[32768];
        DWORD len=GetFullPathNameW(paths[i],32768,path,NULL);
        assert(len && len<32768);
        markers[i]=LoadLibraryExW(path,NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
        assert(markers[i] && GetProcAddress(markers[i],"ScooterUnlimitedTestMarker"));
    }
    assert(runtime_modules()==mask);
}
static void release_markers(void){
    for(unsigned i=0;i<2;i++){
        if(markers[i]) assert(FreeLibrary(markers[i]));
        markers[i]=NULL;
    }
    assert(!runtime_modules());
}
static void scheduled_ticks(unsigned count){
    for(unsigned i=0;i<count;i++){Sleep(INTERVAL_MS+25);run(NULL,0);}
}
static void test_presence(vise_host_api_v1 *host, vise_plugin_entry_fn init,
                          vise_plugin_shutdown_fn stop, unsigned mask){
    vise_plugin_info_v1 info={0};
    populate(3);snapshot();
    int before=image_requests, started=activations;

    // Modules first: opt-in only, repeated refills, F10 off.
    load_markers(mask);
    assert(init(host,&info)==VISE_OK && registered==2);
    assert(info.version.len==strlen(PLUGIN_VERSION));
    assert(!memcmp(info.version.data,PLUGIN_VERSION,info.version.len));
    run(NULL,0);
    assert(image_requests==before && activations==started);
    assert_only(0);
    toggle();
    assert(activations==started+1);
    scheduled_ticks(1);assert_only(0);
    scheduled_ticks(1);assert_only(LIVE+SPENT);
    pair(LIVE,MIRROR,1);snapshot();
    scheduled_ticks(3);assert_only(LIVE+SPENT);
    toggle();
    pair(LIVE,MIRROR,2);snapshot();
    scheduled_ticks(3);assert_only(0);
    stop(host);assert(!registered);
    release_markers();

    // VISE first: discard an F10 queued in a different module context.
    assert(init(host,&info)==VISE_OK && registered==2);
    press(NULL,VK_F10,1,0);
    load_markers(mask);
    run(NULL,0);
    assert(activations==started+1);assert_only(0);
    put32(MIRROR+16,4);snapshot();
    toggle();assert(activations==started+1);assert_only(0);
    populate(2);snapshot();
    toggle();assert(activations==started+2);
    scheduled_ticks(2);assert_only(LIVE+SPENT);

    // Unload just before a refill. A fresh F10 is required in either direction.
    pair(LIVE,MIRROR,3);snapshot();
    scheduled_ticks(2);assert_only(0);
    int stopped=context_stops;
    before=image_requests;
    release_markers();
    scheduled_ticks(3);
    assert(context_stops==stopped+1 && image_requests==before);
    assert_only(0);
    toggle();assert(activations==started+3);
    scheduled_ticks(1);
    before=image_requests;
    load_markers(mask);
    scheduled_ticks(3);
    assert(context_stops==stopped+2 && image_requests==before);
    assert_only(0);
    toggle();assert(activations==started+4);
    scheduled_ticks(2);assert_only(LIVE+SPENT);
    if(mask!=3){
        pair(LIVE,MIRROR,1);snapshot();
        scheduled_ticks(2);assert_only(0);
        load_markers(3);
        scheduled_ticks(1);
        assert(context_stops==stopped+3);assert_only(0);
    }
    stop(host);assert(!registered);
    release_markers();
    printf("PASS: %s | both load orders, local refills, F10, invalid pair, context changes\n",
           mask==1 ? "sixm.dll" : mask==2 ? "sixm_host.dll" : "both markers");
}
int main(void){
    assert(!runtime_modules());
    vise_host_api_v1 h={0};
    h.size=sizeof h;h.abi_major=VISE_ABI_MAJOR;h.abi_minor=VISE_ABI_MINOR;
    h.log=message;h.register_tick=addtick;h.register_key=addkey;
    h.unregister_tick=remove_cb;h.unregister_key=remove_cb;h.target_image=image;
    vise_plugin_info_v1 info={0};
    --h.abi_minor;
    assert(vise_plugin_init(&h,&info)==VISE_ERR_ABI_MISMATCH);
    ++h.abi_minor;
    key_ok=0;assert(vise_plugin_init(&h,&info)==VISE_ERR_NOT_SUPPORTED && registered==0);
    key_ok=1;assert(vise_plugin_init(&h,&info)==VISE_OK && registered==2);
    assert(vise_plugin_init(&h,&info)==VISE_ERR_ALREADY_REGISTERED);
    assert(!valid_story((Story){8,MAX_BYTES+8}) && !valid_story((Story){UINTPTR_MAX-7,4096}));
    img=calloc(1,BUILD_SIZE);
    heap=VirtualAlloc(NULL,bytes,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);assert(img&&heap);
    populate(3);snapshot();run(NULL,0);
    press(NULL,VK_F10,0,0);press(NULL,VK_F10,1,VISE_KEY_MOD_REPEAT);
    press(NULL,VK_F10,1,VISE_KEY_MOD_SHIFT);run(NULL,0);assert(!session.active);assert_only(0);
    for(unsigned i=0;i<=5;i++){
        populate(i);if(i%2)put32(SCREEN+16,LIST);
        snapshot();toggle();assert(session.active);assert_only(0);
        advance(1);assert_only(0);advance(1);
        assert_only(LIVE+0x110);assert(session.refunds==(i?1u:0u));
        toggle();assert(!session.active);
    }
    puts("PASS: initial state, both pages, 0..5 spent, byte-exact active counter only");
    populate(3);toggle();advance(3);assert(session.refunds==1);
    heap[SCREEN+8]=0;heap[8]=0; // phone closed after requesting a vehicle
    for(unsigned i=1;i<=30;i++){
        pair(LIVE,MIRROR,1);
        if(i==10){put32(LIVE+DAY,1700092800);put32(MIRROR+12,1700092800);}
        snapshot();advance(3);assert_only(LIVE+0x110);
        assert(session.refunds==i+1);
    }
    toggle();
    puts("PASS: 30 consecutive simulated charges, including day change");
    populate(3);putptr(MIRROR+OWNER,LIVE+8);reject_now();
    populate(3);put32(MIRROR+12,0);reject_now();
    populate(3);put32(MIRROR+16,1);reject_now();
    populate(3);put32(MIRROR+8,0);put32(LIVE+MEMBERSHIP,0);reject_now();
    populate(3);put32(LIVE+DAY,0);put32(MIRROR+12,0);reject_now();
    populate(6);reject_now();
    populate(2);heap[8]=0;reject_now();
    populate(2);memcpy(heap+4200,heap,0x190);reject_now();
    populate(2);putptr(0x50,bytes-8);reject_now();
    populate(2);putptr(LIVE+0x28,bytes-8);reject_now();
    populate(2);putptr(0x50,0);reject_now();
    populate(2);put32(SERVICE_TYPE+28,884);reject_now();
    populate(2);put32(COPY_TYPE+16,0);reject_now();
    populate(2);put32(CONTROLLER_TYPE+144,0);reject_now();
    populate(2);put32(SERVICE_TYPE+112,780);reject_now();
    populate(2);memset(heap+LIVE,0xff,8);reject_now();
    puts("PASS: 16 rejected contexts, no writes");
    populate(2);toggle();advance(1);put32(MIRROR+16,1);
    snapshot();advance(4);assert(!session.active);assert_only(0);
    populate(3);toggle();State stale=session.current;pair(LIVE,MIRROR,4);
    snapshot();assert(!refund(session.heap,stale));assert_only(0);toggle();
    populate(1);toggle();memset(heap+LIVE,0,792);pair(MOVED,MOVED_COPY,1);
    snapshot();advance(3);assert(session.current.object==(uintptr_t)heap+MOVED);
    assert_only(0);advance(2);assert_only(MOVED+0x110);toggle();
    populate(2);toggle();memset(heap+LIVE,0,792);pair(MOVED,MOVED_COPY,2);pair(4336,5248,2);
    snapshot();advance(3);assert(!session.active);assert_only(0);
    populate(1);toggle();snapshot();DWORD prot=0;
    assert(VirtualProtect(heap,bytes,PAGE_READONLY,&prot));advance(3);
    assert(!session.active);assert_only(0);assert(VirtualProtect(heap,bytes,PAGE_READWRITE,&prot));
    puts("PASS: unstable mirror, stale read, relocation, ambiguous pair and read-only pages");
    populate(2);toggle();snapshot();
    load_markers(1);
    assert(!refund(session.heap,session.current));assert_only(0);
    update(session.next);assert(!session.active);
    release_markers();
    puts("PASS: module change before final counter update");
    vise_plugin_shutdown(&h);assert(registered==0&&logged>0);
    HMODULE dll=LoadLibraryW(L".\\ScooterUnlimited.asi");
    assert(dll && GetProcAddress(dll,"vise_plugin_init") && GetProcAddress(dll,"vise_plugin_shutdown"));
    vise_plugin_entry_fn init=(vise_plugin_entry_fn)GetProcAddress(dll,"vise_plugin_init");
    vise_plugin_shutdown_fn stop=(vise_plugin_shutdown_fn)GetProcAddress(dll,"vise_plugin_shutdown");
    for(unsigned mask=1;mask<=3;mask++) test_presence(&h,init,stop,mask);
    // Positive control: both files remain on disk, neither is loaded.
    assert(init(&h,&info)==VISE_OK && registered==2);
    assert(info.name.len == strlen("ScooterUnlimited"));
    assert(!memcmp(info.name.data, "ScooterUnlimited", info.name.len));
    puts("PASS: ScooterUnlimited metadata and log prefix");
    assert(run!=tick && press!=key);
    populate(3);snapshot();toggle();assert_only(0);
    for(int i=0;i<4;i++){Sleep(110);run(NULL,0);}
    assert_only(LIVE+0x110);toggle();pair(LIVE,MIRROR,1);snapshot();Sleep(120);run(NULL,0);assert_only(0);
    stop(&h);assert(!registered);assert(FreeLibrary(dll));
    assert(VirtualFree(heap,0,MEM_RELEASE));free(img);
    puts("PASS: compiled ASI on a mock host, F10 toggle, shutdown");
    return 0;
}
