/* cpl_hmi_services.inc: native HMI services: HmiMain's build profiles, the audio connection listeners and the
 * firmware check (iba_check), the connection table (HSCT) and 0x80's entertainment connections, cicaalive's start and
 * end, the camera / PDC guard, the menu layer and the CIC's system log.
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ======================= native HMI services ======================= */
/* AAPlugin's, with its checks, without its video route: CarPlay's differences are the
 * busy check against a cicaalive that is not ours (foreign_live()) and telling libcicplay when the
 * display is ours (route_set()). */
#include "cpl_state.h"
#include "hmi_object.h"
#include "iba_firmware.h"
#include "iba_marshal.h"
#include "iba_profiles.h"
#include "ptt_scan.h"
#include "ptt_stock.h"
#include "mfl_roller.h"
#include "dark_mode.h"
#include "hud_arrow.h"
#include "hmi_code.h"
#include "kombi_obc.h"
#include "kombi_list.h"
#include "tui_key_scan.h"
#include "cpl_buttons.h"
#include "hsct_resolve.h"
#include "../bt/bt_phones.h"
extern "C" {
#include "../common/cpl_name.h"
}
#include "cpl_clamp.h"
/* HmiMain build profile (iba_profiles.h). 0 until iba_profile_select() found one;
 * until then iba_a() returns the E9x address unchanged. */
static const IbaProfile* g_iba_profile = 0;
static int g_iba_profile_done = 0;
static unsigned long iba_xlat(const IbaProfile* p, unsigned long a) {
    for (unsigned i = 0; p && i < p->nxlat; ++i) if (p->xlat[i].from == a) return p->xlat[i].to;
    return a;
}
static unsigned long iba_a(unsigned long a) { return iba_xlat(g_iba_profile, a); }
/* HmiMain's functions and data the plugin calls or reads, at their E9x addresses (iba_a() translates them; what each
 * is, per build: the rows of iba_profiles.h). */
static const unsigned long kIbaTargetCtor = 0x08201c58UL,        /* CDelegateTarget ctor */
                           kIbaTargetDtor = 0x08d6ed6cUL,        /* CDelegateTarget dtor */
                           kIbaAddListener = 0x082c2148UL,       /* addListener */
                           kIbaAddListenerProp = 0x082c2268UL,   /* addListener (property) */
                           kIbaCmFactory = 0x08b9d1b0UL,         /* the connection master's factory */
                           kIbaCmBuildVptr = 0x0920cbbcUL,       /* vptr N20CPxyConnectionMaster24CBuildHighSyncConnectionE */
                           kIbaCmBuild = 0x08b9d308UL,           /* build an audio connection (cm build) */
                           kIbaCmRemove = 0x08b9d460UL,          /* remove an audio connection (cm remove) */
                           kIbaPropValid = 0x08d1ae64UL,         /* a property's valid() */
                           kIbaRoleId = 0x08d6ebbcUL,            /* role id */
                           kIbaDrawGetter = 0x08ae34e4UL,        /* draw getter */
                           kIbaLmSetAlpha = 0x08af0210UL,        /* COSQNXGFLayerMgr SetAlpha */
                           kIbaLmGetAlpha = 0x08af0278UL,        /* COSQNXGFLayerMgr GetAlpha */
                           kIbaVideoLayerCounter = 0x091fda28UL, /* s_videoLayerEnablingCounter: clients with layer 26 on */
                           kIbaCurPu = 0x08d5c528UL,             /* the current ProcUnit */
                           kIbaExecAdd = 0x08d5f9a4UL;           /* executor add */
enum { IBA_SIG_BYTES = 32 };   /* a fingerprint: the bytes[32] of IbaAnchor, IbaMarshalSig, IbaSigFix */
static int iba_sig_ok(const IbaProfile* p, unsigned long a, const unsigned char* bytes) {
    for (unsigned i = 0; i < p->nfix; ++i) if (p->fix[i].from == a) { bytes = p->fix[i].bytes; break; }
    const unsigned char* code = (const unsigned char*)iba_xlat(p, a);
    if (!code) return 1;   /* a row to 0: the build has no such function (iba_profiles.h), nothing calls it */
    for (unsigned j = 0; j < IBA_SIG_BYTES; ++j) if (code[j] != bytes[j]) return 0;
    return 1;
}
/* First profile whose anchors and marshal fingerprints all match the running HmiMain. */
static const IbaProfile* iba_profile_select() {
    if (g_iba_profile_done) return g_iba_profile;
    g_iba_profile_done = 1;
    for (unsigned p = 0; p < IBA_N(kIbaProfiles); ++p) {
        const IbaProfile* pr = &kIbaProfiles[p];
        int bad = 0;
        for (unsigned i = 0; !bad && i < IBA_N(kIbaAnchors); ++i) bad = !iba_sig_ok(pr, kIbaAnchors[i].address, kIbaAnchors[i].bytes);
        for (unsigned i = 0; !bad && i < IBA_N(kIbaMarshalSigs); ++i) bad = !iba_sig_ok(pr, kIbaMarshalSigs[i].address, kIbaMarshalSigs[i].bytes);
        if (!bad) { g_iba_profile = pr; return pr; }
    }
    return 0;
}
static int auto_busy_control();
static void auto_tick(void*);
static void dark_tick(long);
static void hud_tick(long);
static int hud_needs_tick();
static void* volatile g_nav_obj = 0;               /* HmiMain's CPxyNavigation, from gps_hook */
static void car_tick(long);
static void obc_tick(long);
static int obc_owes();
static void klist_tick(long);
static int klist_owes();
static int klist_needs_tick();
static int obc_needs_tick();
static void klist_poke();
static int klist_tel();
static int klist_wheel_open();
static void klist_wheel(int step, int push);
static int klist_songs_take(int push, int src);
static int klist_songs_wheel(int step, int push);
static void cds_tick(long);
static int auto_is_shutdown();
static void auto_fail_control(const char*);
static const char* volatile g_iba_msg = "";
static void iba_ui(void*, const char* s) { g_iba_msg = s; clog(s); }
static CplState g_iba;
static unsigned long g_iba_target[5];   /* CDelegateTarget: vptr + 16-byte list */
static int g_iba_target_live = 0, g_iba_checked = 0;
static int g_iba_tid = -1;
static int g_iba_sig_bad = 0;
static void *g_iba_cm = 0;
static void* g_iba_mgr = 0;
static unsigned g_iba_sequence = 0;
static int g_iba_layer = 0;               /* display up: show step done, hide step not yet */
static int g_iba_suspended = 0;
static const char* const kIbaNames[] = {"check", "request audio 0x80", "show picture", "hide picture",
 "release audio", "waiting for ACK", "display running", "finished", "failed"};
static void* iba_off(void* p, unsigned n) { return (char*)p + n; }
/* The build's object layout (iba_profiles.h): kIbaLayoutStd but where a profile has its own (B0909-500-0920E). The
 * connection master's members (and its listener lists) sit pxy_delta bytes off kIbaLayoutStd's, and COSQNXGFLayerMgr's
 * SetAlpha / GetAlpha / commit lm_slot_delta slots off 14 / 15 / 18: both 0 but for B1003-500-0947B (-8 and -1) and
 * B0909-500-0920E (its own layout, -1). */
static const IbaLayout* iba_lay() { return g_iba_profile && g_iba_profile->layout ? g_iba_profile->layout : &kIbaLayoutStd; }
enum CmMember { CM_BUILD, CM_REMOVE, CM_HSCT, CM_BUILD_ACK, CM_BUILD_ERR, CM_REMOVE_ACK, CM_REMOVE_ERR };
static unsigned cm_off(CmMember m) {
    const IbaLayout* l = iba_lay();
    unsigned o = m == CM_BUILD ? l->cm_build : m == CM_REMOVE ? l->cm_remove : m == CM_HSCT ? l->cm_hsct
               : m == CM_BUILD_ACK ? l->cm_build_ack : m == CM_BUILD_ERR ? l->cm_build_err
               : m == CM_REMOVE_ACK ? l->cm_remove_ack : l->cm_remove_err;
    return g_iba_profile && !g_iba_profile->layout ? o + g_iba_profile->pxy_delta : o;
}
static void* iba_cm(CmMember m) { return iba_off(g_iba_cm, cm_off(m)); }
/* COSQNXGFLayerMgr's SetAlpha / GetAlpha / commit (lm_slot adds the build's delta); COSQNXGFDraw's begin, end and
 * layer manager getter (vptr word 20); a layer's alpha when nothing of it is hidden. */
enum { LM_SLOT_SET_ALPHA = 14, LM_SLOT_GET_ALPHA = 15, LM_SLOT_COMMIT = 18,
       DRAW_SLOT_END = 9, DRAW_SLOT_BEGIN = 11, DRAW_SLOT_LAYER_MGR = 20, ALPHA_OPAQUE = 255 };
static unsigned lm_slot(unsigned s) { return s + (g_iba_profile ? g_iba_profile->lm_slot_delta : 0); }
static int iba_before(const char* tag) {
    if (g_logs) { char b[112]; unsigned n = put_str(b, 0, "BEFORE "); n = put_str(b, n, tag); b[n] = 0; clog(b); }
    if (pthread_self() != g_iba_tid) { g_iba.failed = 1; return 0; }
    return 1;
}
static int iba_event(CplOp op, unsigned h, int ok) {
    if (pthread_self() != g_iba_tid) { g_iba_suspended = 1; return 0; }
    int accepted = g_iba.ack(op, h, ok);
    if (accepted) { clog_val(kIbaNames[op], ok); }
    return accepted;
}
/* The audio connection listeners (cm+0x754/0x6f4 request, cm+0x7ec/0x78c release)
 * report every request made through this proxy, by handle: the voice code's own
 * requests (0x31, and 0x80 again after voice) and the prompts' (0x58) are taken by voice_result() and
 * prompt_result() first. */
static int voice_result(int release, unsigned h, int ok);
static int prompt_result(int release, unsigned h, int ok);
static void voice_media_released();
static int voice_media_displaced();
static void clog_media(const char*, int);
static void iba_audio_ack(void*, unsigned short h) {
    if (!voice_result(0, h, 1) && !prompt_result(0, h, 1) && iba_event(CPL_OP_AUDIO, h, 1)) clog_media("answer, granted", 1);
}
static void iba_audio_err(void*, unsigned short h, unsigned char) {
    if (voice_result(0, h, 0) || prompt_result(0, h, 0)) return;
    if (!iba_event(CPL_OP_AUDIO, h, 0)) return;
    clog_media("answer, granted", 0);
    g_iba_msg = CPL_MSG_SOURCE_REFUSED;
}
static int ent_taken();   /* 0x80 is our source and another one has taken its place */
static void iba_release_ack(void*, unsigned short h) {
    if (voice_result(1, h, 1) || prompt_result(1, h, 1)) return;
    if (iba_event(CPL_OP_RELEASE, h, 1)) { clog_media("release answer, ok", 1); voice_media_released(); }
}
/* Releasing 0x80 while 0x31 or another source displaced it (or after the request that should have brought it back
 * was refused) may be refused: 0x80 is not ours then, so that is taken as released rather than leaving the player
 * blocked with "resources held". */
static void iba_release_err(void*, unsigned short h, unsigned char) {
    if (voice_result(1, h, 0) || prompt_result(1, h, 0)) return;
    if ((voice_media_displaced() || ent_taken()) && pthread_self() == g_iba_tid) {
        if (iba_event(CPL_OP_RELEASE, h, 1)) { clog("release of the media audio refused while displaced: taken as released"); voice_media_released(); }
        return;
    }
    if (iba_event(CPL_OP_RELEASE, h, 0)) clog_media("release answer, ok", 0);   /* sent again by media_unanswered */
}
static int iba_signatures() {
    const IbaProfile* pr = iba_profile_select();
    if (!pr) {   /* report the first anchor that differs from the E9x build */
        for (unsigned i = 0; i < IBA_N(kIbaAnchors); ++i)
            if (!iba_sig_ok(&kIbaProfiles[0], kIbaAnchors[i].address, kIbaAnchors[i].bytes)) {
                g_iba_sig_bad = (int)kIbaAnchors[i].address; clog_val("SIGNATURE_MISMATCH", g_iba_sig_bad); break;
            }
        return 0;
    }
    if (g_logs) { char b[112]; unsigned n = put_str(b, 0, "HmiMain profile "); n = put_str(b, n, pr->name); b[n] = 0; clog(b); }
    return 1;
}
static int iba_list(CmMember m, void* cb, int property = 0) {
    typedef int (*AddListener)(void*, void*, void*, unsigned);
    if (!iba_before("register listener")) return 0;
    return ((AddListener)(property ? iba_a(kIbaAddListenerProp) : iba_a(kIbaAddListener)))(iba_cm(m), g_iba_target, cb, 0);
}
/* The connection master's HighSyncConnectionTableExt (cm+0x890, layout cm_hsct): every audio connection
 * that is built, as 8-byte entries {u16 connection id, u16 pad, u32 state}; the entry
 * count is the byte at +116, the array pointer the word at +132 (layout hsct_count / hsct_array). Resolved at run time via
 * dlsym (_ZTVN20CPxyConnectionMaster27CHighSyncConnectionTableExtE + 8) rather than per-build
 * address tables, and verified against the object at cm+0x890 before use. */
enum { HSCT_ENTRY_BYTES = 8, HSCT_ENTRY_STATE_AT = 4 };   /* the table's entries, above */
static unsigned long hsct_vptr_want(void* self = 0) {
    if (!g_iba_profile) return 0;
    if (!self) self = dlopen(0, RTLD_NOW);
    return self ? hsct_vptr_from_vtable(dlsym(self, HSCT_VTABLE_SYM)) : 0;
}
static int g_hsct_on = 0;
static char g_hsct_last[200];
static void hsct_log(const char* why) {
    if (!g_logs || !g_hsct_on || !g_iba_cm) return;
    void* prop = iba_cm(CM_HSCT);
    typedef int (*Valid)(void*);
    char b[200]; unsigned n = put_str(b, 0, "HSCT ");
    if (!((Valid)iba_a(kIbaPropValid))(prop)) n = put_str(b, n, "(not valid)");
    else {
        unsigned count = *((unsigned char*)prop + iba_lay()->hsct_count);
        const unsigned char* arr = *(const unsigned char* const*)((char*)prop + iba_lay()->hsct_array);
        n = put_str(b, n, "n="); n = put_int(b, n, (int)count);
        for (unsigned i = 0; arr && i < count && i < 16 && n < 170; ++i) {
            unsigned id = *(const unsigned short*)(arr + HSCT_ENTRY_BYTES * i);
            unsigned st = *(const unsigned*)(arr + HSCT_ENTRY_BYTES * i + HSCT_ENTRY_STATE_AT);
            n = put_str(b, n, " 0x");
            static const char hx[] = "0123456789abcdef";
            for (int s = 8; s >= 0; s -= 4) b[n++] = hx[(id >> s) & 15];
            n = put_str(b, n, "/"); n = put_int(b, n, (int)st);
        }
    }
    b[n] = 0;
    if (str_eq(b, g_hsct_last)) return;
    copy_str(g_hsct_last, b, sizeof g_hsct_last);
    n = put_str(b, n, " ("); n = put_str(b, n, why); n = put_str(b, n, ")"); b[n] = 0;
    clog(b);
}

static void mute_pause_seen();
static void ent_renew_seen();
static void voice_hsct_seen();
static void hsct_changed(void*, void*) { hsct_log("changed"); mute_pause_seen(); ent_renew_seen(); voice_hsct_seen(); }

/* ---- CarPlay's sound: entertainment source 0x80 on the DRA300's decoder 3 ----
 * Connection 0x80: AUX IN of the head unit (FBlock 24.01, HmiMain source 17, entertainment). Its default input is the
 * analog AUX1; the helper auxsrc changes Second's name for it to DEC2, the DRA300's decoder 3, which libcicplay feeds
 * (aux_ensure, poll thread). Without that nothing is requested. cicaalive sends the DM642 video only. Only enabled
 * where the connection table and entData/irtData resolve at run time, because they report when another source is
 * picked. When decoder 3 fails the page says so and the picture goes on without sound. */
enum { CONN_ENT = 0x80 };
static int g_ent_seen = 0;                       /* 0x80 was listed in this display */
static int g_ent_stray = 0;                      /* a request was given up: 0x80 may still get connected */
static long g_ent_gone_ms = 0; static int g_ent_other = 0;
static volatile int g_aux = 0;                   /* AuxIn's input: 0 not set yet, 2 DEC2, -1 auxsrc failed (this session) */
enum { AUX_DEC2 = 2, AUX_FAILED = -1 };
/* Decoder 3 (poll thread): the probe at the session start, then cicplay_audio_state each second. Not working -> a note on
 * the status line and one log line with a stable code (aux_ensure); working again -> the note goes. */
static volatile int g_dra_fail = 0;              /* 0 works or not known yet, 1 the probe failed, 2 failed in a display */
enum { DRA_PROBE_FAILED = 1, DRA_FAILED = 2 };
static const char* volatile g_dra_note = "";     /* status line */
static const char* media_name() { return "0x80"; }
static void clog_media(const char* what, int v) {
    char b[112]; unsigned n = put_str(b, 0, "media audio "); n = put_str(b, n, media_name()); n = put_str(b, n, ": ");
    n = put_str(b, n, what); b[n] = 0; clog_val(b, v);
}
static unsigned long g_hsct_vptr = 0;            /* 0: table/vptr not resolved or not verified */
/* Entertainment connections on the speakers: resolved at run time from HmiMain's exported
 * CAudioSourceSinkData::entData minus irtData (with 0x12 mute excluded), bounded by each
 * symbol's ELF dynsym st_size via _r_debug (hsct_resolve.h). */
static unsigned short g_ent_conns[HSCT_MAX_ENT_CONNS];
static unsigned g_ent_conns_n = 0;
static int g_hsct_err = 0;                       /* last logged resolution failure, avoids repeat spam */
/* Its values: the log line's tag (no_vtable, no_ent_syms, bad_vptr; bad_ent_table + the parser's HsctErr). */
enum { HSCT_SAID_NO_VTABLE = 100, HSCT_SAID_NO_ENT_SYMS = 101, HSCT_SAID_BAD_VPTR = 102, HSCT_SAID_BAD_TABLE = 200 };
/* Discs: their player holds the DSP (writer_dm642) as long as its graph lives. */
static const unsigned short kDiscConns[] = {0x24, 0x27, 0x28, 0x86, 0xb4, 0xb7};
static int ent_conns_load(void* self) {
    if (g_ent_conns_n > 0) return HSCT_OK;
    if (!self) return HSCT_ERR_ARG;
    const char* ent_sym = HSCT_ENT_DATA_SYM;
    const unsigned char* ent = (const unsigned char*)dlsym(self, HSCT_ENT_DATA_SYM);
    const unsigned char* irt = (const unsigned char*)dlsym(self, HSCT_IRT_DATA_SYM);
    const struct HsctRDebug* rdbg = (const struct HsctRDebug*)dlsym(self, "_r_debug");
    int no_irt = 0;   /* B1003-500-0947B: neither table, one CAudioSourceSinkData::data with entData's rows, no IRT rows */
    if (!ent && !irt) { ent = (const unsigned char*)dlsym(self, HSCT_DATA_SYM); no_irt = ent != 0; if (no_irt) ent_sym = HSCT_DATA_SYM; }
    if (!ent || (!irt && !no_irt) || !rdbg) {
        if (g_hsct_err != HSCT_SAID_NO_ENT_SYMS) {
            g_hsct_err = HSCT_SAID_NO_ENT_SYMS;
            char b[160]; unsigned n = put_str(b, 0, "[cpl.hsct.no_ent_syms] missing entData=");
            n = put_hex(b, n, (unsigned long)ent); n = put_str(b, n, " irtData=");
            n = put_hex(b, n, (unsigned long)irt); n = put_str(b, n, " _r_debug=");
            n = put_hex(b, n, (unsigned long)rdbg); b[n] = 0; clog(b);
        }
        return HSCT_ERR_NO_SYM;
    }
    unsigned long ent_sz = 0, irt_sz = 0;
    int rc_e = hsct_elf_sym_size(rdbg, ent_sym, (unsigned long)ent, &ent_sz);
    int rc_i = rc_e == HSCT_OK && !no_irt ? hsct_elf_sym_size(rdbg, HSCT_IRT_DATA_SYM, (unsigned long)irt, &irt_sz) : HSCT_OK;
    int rc = rc_e != HSCT_OK ? rc_e : rc_i != HSCT_OK ? rc_i :
             hsct_parse_ent_conns(ent, ent_sz, irt, irt_sz, g_ent_conns, HSCT_MAX_ENT_CONNS, &g_ent_conns_n);
    if (rc != HSCT_OK) {
        g_ent_conns_n = 0;
        if (g_hsct_err != HSCT_SAID_BAD_TABLE + rc) {
            g_hsct_err = HSCT_SAID_BAD_TABLE + rc;
            char b[180]; unsigned n = put_str(b, 0, "[cpl.hsct.bad_ent_table] parse failed err=");
            n = put_int(b, n, rc); n = put_str(b, n, " ent_sz=0x"); n = put_hex(b, n, ent_sz);
            n = put_str(b, n, " irt_sz=0x"); n = put_hex(b, n, irt_sz); b[n] = 0; clog(b);
        }
        return rc;
    }
    if (g_logs) {
        char b[160]; unsigned n = put_str(b, 0, "HSCT: entConns=");
        n = put_int(b, n, (int)g_ent_conns_n); n = put_str(b, n, " (ent=");
        n = put_int(b, n, (int)(ent_sz >> HSCT_ROW_SHIFT)); n = put_str(b, n, " irt=");
        n = put_int(b, n, (int)(irt_sz >> HSCT_ROW_SHIFT)); n = put_str(b, n, ")"); b[n] = 0; clog(b);
    }
    return HSCT_OK;
}
/* Is one of the ids (but not skip) in the connection table: 1, 0, or -1 if the table cannot be read. */
static int hsct_has(const unsigned short* ids, unsigned cnt, unsigned skip, unsigned* state = 0) {
    typedef int (*Valid)(void*);
    if (!g_iba_cm || !g_hsct_vptr) return -1;
    void* prop = iba_cm(CM_HSCT);
    if (*(unsigned long*)prop != g_hsct_vptr || !((Valid)iba_a(kIbaPropValid))(prop)) return -1;
    unsigned count = *((unsigned char*)prop + iba_lay()->hsct_count);
    const unsigned char* arr = *(const unsigned char* const*)((char*)prop + iba_lay()->hsct_array);
    if (!arr) return count ? -1 : 0;
    for (unsigned i = 0; i < count; ++i) {
        unsigned id = *(const unsigned short*)(arr + HSCT_ENTRY_BYTES * i);
        for (unsigned k = 0; id != skip && k < cnt; ++k) if (ids[k] == id) { if (state) *state = *(const unsigned*)(arr + HSCT_ENTRY_BYTES * i + HSCT_ENTRY_STATE_AT); return 1; }
    }
    return 0;
}
static int ent_listed() { static const unsigned short kMine[] = {CONN_ENT}; return hsct_has(kMine, 1, 0); }
static int ent_other_listed() {
    if (!g_ent_conns_n) return -1;
    return hsct_has(g_ent_conns, g_ent_conns_n, CONN_ENT);
}
static int ent_taken() { return g_ent_seen && ent_listed() == 0; }
static void hsct_subscribe(int need) {
    if ((g_hsct_on && g_hsct_vptr && g_ent_conns_n) || !g_iba_cm) return;
    if (!need && !g_logs) return;
    void* self = dlopen(0, RTLD_NOW);
    unsigned long want = hsct_vptr_want(self);
    if (!want) {
        if (g_hsct_err != HSCT_SAID_NO_VTABLE) {
            g_hsct_err = HSCT_SAID_NO_VTABLE;
            clog("[cpl.hsct.no_vtable] HSCT vtable symbol not found");
        }
        return;
    }
    unsigned long got = *(unsigned long*)iba_cm(CM_HSCT);
    if (got != want) {
        if (g_hsct_err != HSCT_SAID_BAD_VPTR) {
            g_hsct_err = HSCT_SAID_BAD_VPTR;
            char b[160]; unsigned n = put_str(b, 0, "[cpl.hsct.bad_vptr] HSCT: unexpected object at cm+0x890 got=");
            n = put_hex(b, n, got); n = put_str(b, n, " want="); n = put_hex(b, n, want); b[n] = 0; clog(b);
        }
        return;
    }
    if (ent_conns_load(self) != HSCT_OK) return;
    g_hsct_err = 0;
    g_hsct_vptr = want;
    if (!g_hsct_on) {
        g_hsct_on = iba_list(CM_HSCT, (void*)&hsct_changed, 1);
        if (g_logs) {
            char b[112]; unsigned n = put_str(b, 0, "HSCT: watching the connection table vptr=0x");
            n = put_hex(b, n, want); n = put_str(b, n, " ok="); n = put_int(b, n, g_hsct_on); b[n] = 0; clog(b);
        }
        hsct_log("start");
    }
}
/* ---- the firmware check and the listeners (iba_check), request handles ---- */
static int iba_check(void* app) {
    if (g_iba_checked) return g_iba.ready;
    if (g_iba_tid == -1) g_iba_tid = pthread_self();
    g_iba_checked = 1;
    if (!iba_before("firmware check")) { iba_ui(app, CPL_MSG_WRONG_HMI_THREAD); return 0; }
    if (!iba_signatures()) { iba_ui(app, CPL_MSG_HMIMAIN_DIFFERENT); return 0; }
    typedef void* (*Factory)(unsigned);
    typedef void (*Ctor)(void*);
    ((Ctor)iba_a(kIbaTargetCtor))(g_iba_target); g_iba_target_live = 1;
    g_iba_cm = ((Factory)iba_a(kIbaCmFactory))(0);
    if (!g_iba_cm) { iba_ui(app, CPL_MSG_AUDIO_SERVICE_MISSING); return 0; }
    if (*(unsigned long*)iba_cm(CM_BUILD) != iba_a(kIbaCmBuildVptr)) { iba_ui(app, CPL_MSG_SERVICE_LAYOUT); return 0; }
#define IBA_LIST(m, f) if (!iba_list(m, (void*)&f)) { iba_ui(app, CPL_MSG_LISTENER_FAILED); return 0; }
    IBA_LIST(CM_BUILD_ACK, iba_audio_ack)
    IBA_LIST(CM_BUILD_ERR, iba_audio_err)
    IBA_LIST(CM_REMOVE_ACK, iba_release_ack)
    IBA_LIST(CM_REMOVE_ERR, iba_release_err)
#undef IBA_LIST
    hsct_subscribe(1);   /* 0x80's display reads the table, logs or not */
    g_iba.checked(); clog("CHECK_OK"); return 1;
}
static void* g_iba_pu = 0;   /* the HMI ProcUnit (iba_capture_pu) */
static unsigned iba_handle() {
    typedef unsigned short (*Role)();
    unsigned pr = iba_lay()->pu_role;   /* no role function: the u16 at ProcUnit + pu_role (B0909-500-0920E) */
    unsigned role = pr ? (g_iba_pu ? *(const unsigned short*)iba_off(g_iba_pu, pr) : 0) : ((Role)iba_a(kIbaRoleId))();
    unsigned h = ((role & 0xffffU) << 4) | 0xf000U;
    return (h + (g_iba_sequence++ & 15U)) & 0xffffU;
}
/* ---- cicaalive: another one on a ring, its start and its end ---- */
static int g_dsp_pid = 0;
static int g_dsp_attempted = 0;
/* Another cicaalive attached to a video ring: CarPlay's own ring (an earlier HmiMain's cicaalive) or Android Auto's
 * (/cicaa_live, only looked at: opened read-only, never created): its pid, else 0. The ring header (aa_ring.h): magic,
 * size, wpos, rpos, reader_pid (set by cicaalive while attached, 0 when it leaves). A pid left behind by a killed
 * cicaalive is not alive any more (kill(pid, 0) -> ESRCH). */
enum { PAGE_BYTES = 4096, RING_READER_PID = 4 };   /* a QNX page; the ring header's word reader_pid */
static int ring_reader(const char* name) {
    int fd = shm_open(name, O_RDONLY, 0);
    if (fd < 0) return 0;
    void* m = mmap(0, PAGE_BYTES, 0x100 /* QNX PROT_READ */, MAP_SHARED, fd, 0);
    close(fd);
    if (m == (void*)-1) return 0;
    const volatile unsigned* h = (const volatile unsigned*)m;
    int pid = h[0] == CPL_LIVE_MAGIC ? (int)h[RING_READER_PID] : 0;
    munmap(m, PAGE_BYTES);
    if (pid <= 0 || pid == g_dsp_pid) return 0;
    if (kill(pid, 0) == 0 || errno != ESRCH) return pid;
    return 0;
}
static int foreign_live() {
    int pid = ring_reader(CPL_LIVE_RING);
    return pid ? pid : ring_reader(CPL_AA_LIVE_RING);
}
/* cicaalive feeds the DM642 from its own process (never decoded in HmiMain). */
static int live_spawn() {
    int other = foreign_live();
    if (other) { clog_val("cicaalive already running (not ours), pid", other); return 0; }
    unlink(CPL_LIVE_STOP);
    if (!iba_before("spawn cicaalive")) return 0;
    /* Display lead: a picture is due CPL_VLEAD_MS after its ring arrival (cpl_paths.h). */
    int lead = CPL_VLEAD_MS;
    char vlead[20]; { unsigned n = put_str(vlead, 0, "vlead="); n = put_int(vlead, n, lead); vlead[n] = 0; }
    /* DSP debug level CPL_DBGLVL (10): the clock comes from the mailbox page's clock block, and cicaalive raises the
     * level to >= 80 if the block drops out. With logs enabled, level 10 stays the baseline with 2 s bursts at level
     * 80 every 60 s (dbgburst=60/2) to sample VBUF, ref lines, and DSP CPU without flooding cicaalive.log. */
    int dbg = CPL_DBGLVL;
    char dbg_arg[20]; { unsigned n = put_str(dbg_arg, 0, "dbglvl="); n = put_int(dbg_arg, n, dbg); dbg_arg[n] = 0; }
    const char* burst_arg = g_logs ? "dbgburst=60/2" : "dbgburst=0";
    /* DSP video flow control (cpl_paths.h): a picture counts as done once the DSP decoded it (the RGB block's decoded
     * count) or once shown, whichever comes first. At most CPL_VFLOW_KB KB and CPL_VPICS pictures are with the DSP and
     * not yet done; cicaalive's main loop and libdspipc's threads run at priority CPL_RTPRIO. */
    int vflow = CPL_VFLOW_KB;
    int vpics = CPL_VPICS;
    int rtprio = CPL_RTPRIO;
    char vflow_arg[20]; { unsigned n = put_str(vflow_arg, 0, "vflow="); n = put_int(vflow_arg, n, vflow); vflow_arg[n] = 0; }
    char vpics_arg[20]; { unsigned n = put_str(vpics_arg, 0, "vpics="); n = put_int(vpics_arg, n, vpics); vpics_arg[n] = 0; }
    char rtprio_arg[20]; { unsigned n = put_str(rtprio_arg, 0, "rtprio="); n = put_int(rtprio_arg, n, rtprio); rtprio_arg[n] = 0; }
    clog_val("cicaalive vflow KB (video sent to the DSP, not yet decoded, 0 off)", vflow);
    clog_val("cicaalive vpics (pictures sent to the DSP, not yet decoded, 0 off)", vpics);
    clog_val("cicaalive rtprio (main loop and libdspipc threads, 0 off)", rtprio);
    clog_val("cicaalive video lead ms", lead);
    /* cicaalive is video-only (audio goes through the DRA300): it holds DSP debug level 100 until the clock start is
     * known, reads the clock from the DSP clock block while libcicplay offers it, and never performs a fresh start or
     * backlog resync (which can stall the DM642).
     * dbglvl=N sets the level after the clock phase (CPL_DBGLVL); kept while the clock block drives, else at
     * least 80 (avSync's "Vid Early"/"Vid Late" lines carry ref=). */
    clog_val("cicaalive dbglvl (DSP level after the clock phase)", dbg);
    clog_val("cicaalive level-80 bursts, 2 s in every 60 s (logs on)", g_logs);
    /* Do not pass vlate: stamping pictures late causes avSync to answer "Vid Late" with "Skip N frames" and freeze
     * display output after the initial PTS-0 pictures. */
    g_dsp_pid = spawnl(P_NOWAIT, CPL_LIVE, CPL_LIVE, "live", g_logs ? CPL_LOGDIR "/cicaalive.log" : "", vlead,
                       dbg_arg, vflow_arg, vpics_arg, rtprio_arg, burst_arg, (char*)0);
    clog_val("cicaalive pid", g_dsp_pid);
    if (g_dsp_pid <= 0) { g_dsp_pid = 0; return 0; }
    return 1;
}
static void live_exit_seen(int st);   /* cicaalive's wait status: a stuck DSP is rebooted before the next session */
/* Show step: cicaalive spawned, and the show step goes on in the same tick (1) while it runs. Under the CIC's start-up
 * load one executor job can wait seconds, so the spawn does not cost a job of its own; cicaalive attaches to the ring
 * and asks for its key frame by itself, whether L1 is configured before or after that. */
static int live_prepare(void* app) {
    if (!g_dsp_attempted) {
        g_dsp_attempted = 1;
        if (!live_spawn()) { g_iba.failed = 1; iba_ui(app, CPL_MSG_LIVE_START_FAILED); return 0; }
    }
    if (!g_dsp_pid) return 0;
    int status = 0; int r = waitpid(g_dsp_pid, &status, WNOHANG);
    int error = r < 0 ? errno : 0;
    if (r == 0) return 1;
    if (r < 0 && error != ECHILD) { if (error != EINTR) g_iba.failed = 1; return 0; }
    if (r > 0) live_exit_seen(status);
    g_dsp_pid = 0; g_iba.failed = 1; iba_ui(app, CPL_MSG_LIVE_ENDED); return 0;
}
static int live_reap() {
    if (!g_dsp_pid) return 1;
    touch(CPL_LIVE_STOP, 0);
    int st = 0; int r = waitpid(g_dsp_pid, &st, WNOHANG);
    int error = r < 0 ? errno : 0;
    if (r < 0 && error != ECHILD) return 0;
    if (r == g_dsp_pid || r < 0) { g_dsp_pid = 0; clog_val("cicaalive exit status", st); if (r > 0) live_exit_seen(st); return 1; }
    return 0;
}
/* ---- the menu layer and the show list: state, the layermanager ---- */
/* While CarPlay is shown the layermanager's list is {CPL_L1_CID_NONE} (nothing of the HMI on display 0; our
 * picture is on L1 below) and the logical layer of the HMI menu (cid 256) has alpha 0. */
typedef int (*LmgrShow)(int*, int, int);
static LmgrShow g_lmgr_show = 0;
static int g_menu_hidden = 0, g_menu_idx = -1, g_menu_reasserts = 0;
/* Native route state of the current display (see the native route section below). */
static int g_rgb_active = 0;     /* cicplay_rgb_start succeeded; not stopped */
static int g_rgb_shown = 0;      /* {CPL_L1_CID_NONE} is the show list (menu hidden, re-asserted), L1 taken or asked */
static int g_rgb_seen = 0;       /* this display had a DSP picture (SHOWING) */
static int g_rgb_pending = 0;    /* a stop waits for the DSP before the unregister: keep ticking */
static long g_rgb_pending_ms = 0, g_rgb_begin_ms = 0;
static int g_rgb_last = -9;      /* last cicplay_rgb_poll() result (logged on change) */
static int g_l1_last = -9;       /* last cicplay_l1_state() (logged on change) */
static void l1_release(const char* why);
static unsigned char g_menu_saved = ALPHA_OPAQUE;
static long g_menu_last = 0;
static unsigned long g_menu_hmi_seen = 0;   /* cicplay_l1_hmi_shows() at our last show */
static int g_hmi_alpha = 0;                 /* the menu layer's alpha over CarPlay: 255 with popups.on, else 0 */
static int menu_list_cid() { return g_hmi_alpha ? CPL_L1_CID_MENU : CPL_L1_CID_NONE; }
static int text_ptr(unsigned long v) { return v >= 0x08000000UL && v < 0x09000000UL; }
static LmgrShow lmgr_show_fn() {
    if (g_lmgr_show) return g_lmgr_show;
    void* h = dlopen("libproject_qnxapp_collect_srvlayermanager_client.so", RTLD_NOW);
    if (!h) h = dlopen("/usr/lib/libproject_qnxapp_collect_srvlayermanager_client.so", RTLD_NOW);
    if (h) g_lmgr_show = (LmgrShow)dlsym(h, "lmgrShowDisplayables");
    return g_lmgr_show;
}
enum { LM_LAYER_CID_SLOT = 17 };   /* a layer object's cid getter */
static int menu_find_layer() {
    if (!g_iba_mgr) return -1;
    for (int i = 0; i < 28; i++) {
        unsigned char* e = (unsigned char*)g_iba_mgr + 16 * i;
        void* obj = *(void**)(e + 12); int cid = -1;
        if (obj) {
            unsigned long* vt = *(unsigned long**)obj;
            if (text_ptr((unsigned long)vt) || ((unsigned long)vt >= 0x09000000UL && (unsigned long)vt < 0x0a000000UL))
                if (text_ptr(vt[LM_LAYER_CID_SLOT])) { typedef int (*Cid)(void*); cid = ((Cid)vt[LM_LAYER_CID_SLOT])(obj); }
        }
        if (cid == CPL_L1_CID_MENU) return i;
    }
    return -1;
}
/* ---------------- camera guard (B1107, B1009) ----------------
 * HmiMain's camera views and PDC would stay under our list {CPL_L1_CID_NONE}, and on B1107 leaving reverse lands on
 * page 20 (Connect) instead of page 410 unless CarPlay tracks the view and reopens page 410 afterwards.
 * Always on for builds in kCamBuilds. While the active application is 11..13 (parking /
 * PDC / rear / top view, side view, night vision), L1 is blocked by cid 28, or the layer 26 counter is not 0, the screen
 * is HmiMain's: L1 is handed back (capture bound back), menu alpha returns, and HmiMain re-applies its OWN list (never
 * {256} alone, which drops cid 28). The view's own focus/visibility events are not MENU (cam_page_event); whether the
 * user switched away during the view is told by the active application after it, and if still in CarPlay's application
 * page 410 is reopened (EVENT_OPEN_CP) and L1 is taken back. Failed checks degrade gracefully (note on the page).
 * need_tuiv: on B1009 page 410 asks for TUI video itself unless tuiv_hook is installed, so counter26 counts only
 * with the hook; on B1107 page 410 never asks for it (verified statically). A build without a row in kCamBuilds
 * has no guard. */
struct CamBuild { const char* profile; unsigned long appmgr, app_vptr, commit, commit_sig0, commit_sig1, draw_begin, draw_end; int need_tuiv; };
static CamBuild kCamBuilds[] = {
    {"B1107-501-1121A (E60 LCI)", 0x092dff88UL, 0x091e01b4UL, 0x08aec5ecUL, 0x4f222fe6UL, 0x88015041UL, 0x08aee7a0UL, 0x08aeb724UL, 0},
    {"B1009-500-1019C (US E9x, Build 91)", 0x08ffc438UL, 0x08f1a65cUL, 0x08a0724cUL, 0x4f222fe6UL, 0x88015041UL, 0x08a09400UL, 0x08a06384UL, 1},
    {"9283417A (E9x)", 0x092e1100UL, 0x091e1320UL, 0x08aed47cUL, 0x4f222fe6UL, 0x88015041UL, 0x08aef630UL, 0x08aec5b4UL, 0},
    {"B1107-501-1123S (F30 Rev 76617)", 0x092e1918UL, 0x091e1afcUL, 0x08aed884UL, 0x4f222fe6UL, 0x88015041UL, 0x08aefa38UL, 0x08aec9bcUL, 0},
    {"B1203-490-1135A (9278067A, China)", 0x092f2634UL, 0x091f1e0cUL, 0x08af81e0UL, 0x4f222fe6UL, 0x88015041UL, 0x08afa394UL, 0x08af7318UL, 0},
    {"B1203-490-1143A (E89 China)", 0x092f3f84UL, 0x091f3750UL, 0x08af8ca4UL, 0x4f222fe6UL, 0x88015041UL, 0x08afae58UL, 0x08af7ddcUL, 0},
    {"B1107-501-1123C (F-series Japan)", 0x092e0668UL, 0x091e0894UL, 0x08aeccd0UL, 0x4f222fe6UL, 0x88015041UL, 0x08aeee84UL, 0x08aebe08UL, 0},
    {"B1203-490-1215A (F-series China)", 0x092f5b34UL, 0x091f4ffcUL, 0x08af931cUL, 0x4f222fe6UL, 0x88015041UL, 0x08afb4d0UL, 0x08af8454UL, 0},
    {"L5 B1107-501-1121A (Rolls-Royce)", 0x092ddbc8UL, 0x091ddee0UL, 0x08ae61f4UL, 0x4f222fe6UL, 0x88015041UL, 0x08ae83a8UL, 0x08ae532cUL, 0},
    {"L5 B1203-490-1207A (Rolls-Royce China)", 0x092f28e4UL, 0x091f2164UL, 0x08af2d48UL, 0x4f222fe6UL, 0x88015041UL, 0x08af4efcUL, 0x08af1e80UL, 0},
    {"B1103-500-1048A (E9x LCI, C16A)", 0x0929c044UL, 0x091a1790UL, 0x08ac8d24UL, 0x4f222fe6UL, 0x88015041UL, 0x08acaed8UL, 0x08ac7e5cUL, 0},
    {"B1009-500-1023BJ (Build 106)", 0x08ffc020UL, 0x08f1a244UL, 0x08a06e84UL, 0x4f222fe6UL, 0x88015041UL, 0x08a09038UL, 0x08a05fbcUL, 1},
    {"B1009-500-1023C (Build 107)", 0x08ffb2b0UL, 0x08f19574UL, 0x08a06304UL, 0x4f222fe6UL, 0x88015041UL, 0x08a084b8UL, 0x08a0543cUL, 1},
    {"B1103-500-1049A (Build 44)", 0x0929c104UL, 0x091a1850UL, 0x08ac8df0UL, 0x4f222fe6UL, 0x88015041UL, 0x08acafa4UL, 0x08ac7f28UL, 0},
    {"B1009-500-1023AJ (Build 100)", 0x08ffc040UL, 0x08f1a264UL, 0x08a06e88UL, 0x4f222fe6UL, 0x88015041UL, 0x08a0903cUL, 0x08a05fc0UL, 1},
    {"B1009-500-1023B (Build 103)", 0x08ffb2b0UL, 0x08f19574UL, 0x08a06308UL, 0x4f222fe6UL, 0x88015041UL, 0x08a084bcUL, 0x08a05440UL, 1},
    {"B1107-501-1123B (F10 1107)", 0x092defa8UL, 0x091df1d4UL, 0x08aec610UL, 0x4f222fe6UL, 0x88015041UL, 0x08aee7c4UL, 0x08aeb748UL, 0},
    {"B1107-501-1123I (Build 23)", 0x092e0850UL, 0x091e0a78UL, 0x08aecebcUL, 0x4f222fe6UL, 0x88015041UL, 0x08aef070UL, 0x08aebff4UL, 0},
    {"B1107-501-1123Q (Build 41)", 0x092e18f8UL, 0x091e1adcUL, 0x08aed884UL, 0x4f222fe6UL, 0x88015041UL, 0x08aefa38UL, 0x08aec9bcUL, 0},
    /* B1003-500-0947B: commit is COSQNXGFLayerMgr slot 17 there (lm_slot); no TUI service to hook: its TUI page
     * (CAbstractTerminalUI) builds source 9 itself when shown, so counter26 counts only with a hook, as on B1009 */
    {"B1003-500-0947B (Build 51)", 0x08dc6f08UL, 0x08d005bcUL, 0x088a87e8UL, 0x4f222fe6UL, 0x88015041UL, 0x088ad380UL, 0x088a7920UL, 1},
    /* B0909-500-0920E: as 0947B (commit slot 17, no TUI service); its getActiveApp returns the same +60 */
    {"B0909-500-0920E (Build 84)", 0x08d01000UL, 0x08c419f8UL, 0x0882ef50UL, 0x4f222fe6UL, 0x88015041UL, 0x08831124UL, 0x0882e0a8UL, 1},
    {"B1107-501-1123O (Build 38)", 0x092e14f0UL, 0x091e170cUL, 0x08aed568UL, 0x4f222fe6UL, 0x88015041UL, 0x08aef71cUL, 0x08aec6a0UL, 0},
};
static const CamBuild* g_cam_b = 0;   /* checked: the guard works */
/* g_cam: above, with the display's state */
static int g_cam_off = 0;             /* ticks since the last view */
enum { CAM_COOLDOWN_TICKS = 2 };      /* the view's cooldown (cam_page_event) */
static int g_cam_last = -1;           /* last logged state */
static int g_cam_open = 0;            /* the open of page 410 waits for the view's end (cam_event) */
static int g_cam_app = -1;            /* the application before the view, -1 not known */
static int g_cam_left = 0;            /* the user left CarPlay during the view (cam_leave) */
static const char* volatile g_cam_note = "";   /* status line */
static int tuiv_installed();
static int auto_request(int);
/* HMI thread, once g_iba_mgr and the draw object are known: verify the addresses; always returns 1 (degrades cleanly). */
static int cam_arm() {
    const CamBuild* b = 0;
    for (unsigned i = 0; i < IBA_N(kCamBuilds); ++i)
        if (g_iba_profile && str_eq(kCamBuilds[i].profile, g_iba_profile->name)) b = &kCamBuilds[i];
    if (!b || g_cam_b) return 1;
    typedef void* (*Draw)(); void* draw = ((Draw)iba_a(kIbaDrawGetter))();
    void* self = dlopen(0, RTLD_NOW);
    unsigned long* appvt = self ? (unsigned long*)dlsym(self, "_ZTV22CHmiApplicationManager") : 0;
    unsigned long* mvt = g_iba_mgr ? *(unsigned long**)g_iba_mgr : 0;
    unsigned long* dvt = draw ? *(unsigned long**)draw : 0;
    int ok = appvt && (unsigned long)appvt + VTABLE_HEAD_BYTES == b->app_vptr && *(unsigned long*)b->appmgr == b->app_vptr &&
             mvt && mvt[lm_slot(LM_SLOT_COMMIT)] == b->commit && *(const unsigned long*)b->commit == b->commit_sig0 &&
             *(const unsigned long*)(b->commit + 4) == b->commit_sig1 &&
             dvt && dvt[DRAW_SLOT_BEGIN] == b->draw_begin && dvt[DRAW_SLOT_END] == b->draw_end;
    clog_val("camera guard armed", ok ? 1 : 0);
    if (ok) g_cam_b = b;
    g_cam_note = "";
    if (!ok) { g_cam_note = CPL_MSG_NOTE_NO_CAMERA_GUARD; clog("camera guard: checks failed, CarPlay runs without it"); }
    return 1;
}
/* The active application (word at +60 of the static application manager), -1 if it is not what was checked. */
enum { APPMGR_ACTIVE_WORD = 15 };   /* +60 */
static int cam_app() {
    if (!g_cam_b || *(unsigned long*)g_cam_b->appmgr != g_cam_b->app_vptr) return -1;
    return (int)((volatile unsigned long*)g_cam_b->appmgr)[APPMGR_ACTIVE_WORD];
}
/* cam_view() from HmiMain's memory alone, for any thread (l1_auto: libcicplay's flip thread). */
static int cam_view_mem() {
    if (!g_cam_b) return 0;
    int app = cam_app();
    if (app < 0) return 0;
    if (app >= CIC_APP_VIEW_FIRST && app <= CIC_APP_VIEW_LAST) return 1;
    return (!g_cam_b->need_tuiv || tuiv_installed()) && *(volatile unsigned long*)iba_a(kIbaVideoLayerCounter) != 0;
}
/* libcicplay's flip thread saw a view while our picture had the screen (l1_auto): which application, for the log. */
static volatile int g_cam_seen = 0;
static volatile int g_cam_seen_app = -1;
/* 1: a camera / PDC view has (or may have) the screen. Unknown appmgr counts as 0 (degrades cleanly). */
static int cam_view() {
    if (!g_cam_b) return 0;
    if (g_cp_l1_state && g_cp_l1_state() == CPL_L1ST_BLOCKED) return 1;
    return cam_view_mem();
}
/* HmiMain re-applies its own list: the menu layer's alpha back, dirty flag (mgr + 4), commit. No list of ours. */
static void cam_give_back() {
    typedef void* (*Draw)(); void* draw = ((Draw)iba_a(kIbaDrawGetter))();
    if (!g_iba_mgr || !draw) return;
    unsigned long* vt = *(unsigned long**)g_iba_mgr; unsigned long* dvt = *(unsigned long**)draw;
    typedef int (*Begin)(void*); typedef void (*End)(void*); typedef void (*Commit)(void*);
    typedef int (*GetAlpha)(void*, unsigned, unsigned char*); typedef void (*SetAlpha)(void*, unsigned, unsigned);
    int d = ((Begin)dvt[DRAW_SLOT_BEGIN])(draw);
    int i = menu_find_layer(); if (i < 0) i = g_menu_idx;
    if (i >= 0) {
        unsigned char a = 0;
        if (((GetAlpha)vt[lm_slot(LM_SLOT_GET_ALPHA)])(g_iba_mgr, (unsigned)i, &a) && a == 0)
            ((SetAlpha)vt[lm_slot(LM_SLOT_SET_ALPHA)])(g_iba_mgr, (unsigned)i, g_menu_saved ? g_menu_saved : ALPHA_OPAQUE);
    }
    unsigned long* dirty = (unsigned long*)g_iba_mgr + 1;
    if (*dirty != 1) *dirty = 1;
    ((Commit)vt[lm_slot(LM_SLOT_COMMIT)])(g_iba_mgr);
    if (d == 1) ((End)dvt[DRAW_SLOT_END])(draw);
    if (*dirty == 1) {   /* not applied: at least menu and camera */
        LmgrShow f = lmgr_show_fn(); int cids[2] = {CPL_L1_CID_MENU, CPL_L1_CID_CAMERA}; int rc = f ? f(cids, 2, 0) : -1;
        clog_val("camera guard: HmiMain did not re-apply, list {256, 28} rc", rc);
    }
    g_menu_idx = -1; g_menu_saved = ALPHA_OPAQUE;
}
/* keep: the user went to another page while a view was up. As a focus loss: the poll thread hides or stops the display,
 * and until it has, rgb_show does not bring the picture back. */
static void cam_leave(const char* why) { g_cam_left = 1; g_live_user = 0; g_focus_left = 1; screen_visible_sync(); clog(why); }
/* HMI thread, every tick before rgb_tick / menu_hold: 1 a view has the screen. */
static int cam_tick() {
    if (!g_cam_b || !g_iba_mgr) return 0;
    if (!g_iba_layer) { g_cam = 0; return 0; }   /* no display: nothing to guard */
    int v = cam_view();
    if (v != g_cam_last) { g_cam_last = v; clog_val("camera guard: view on screen", v); clog_val("  active application", cam_app());
        clog_val("  layer 26 counter", (int)*(unsigned long*)iba_a(kIbaVideoLayerCounter)); }
    if (g_cam_seen) {
        clog_val("camera guard: libcicplay saw the view first, application then", g_cam_seen_app);
        g_cam_seen = 0;
    }
    /* The view came and went between two jobs: libcicplay gave the screen back, so it is taken up again as after any view. */
    if (!v && g_rgb_shown && g_live_user && g_cp_l1_state && g_cp_l1_state() == CPL_L1ST_GIVEN) {
        clog("camera guard: the view is over already"); v = 1;
    }
    if (v) {
        g_cam_off = 0;
        if (!g_cam) { g_cam = 1; tilt_release("camera view"); tui_keys_release("camera view"); }
        /* also when our list came up in a moment the view was not known yet */
        l1_release("L1: camera guard, view on screen -> capture bound back");
        if (g_menu_hidden) {
            g_menu_hidden = 0; g_rgb_shown = 0;
            cam_give_back(); g_menu_reasserts = 0; g_menu_last = 0;
            clog("camera guard: picture off the screen, HmiMain's own list re-applied");
        }
        return 1;
    }
    if (!g_cam) { g_cam_app = cam_app(); return 0; }
    int app = cam_app();
    if (g_live_disp && g_live_user && g_cam_app >= 0 && app >= 0 && app != g_cam_app)
        cam_leave("camera guard: another application after the view -> leave CarPlay display");
    if (++g_cam_off >= CAM_COOLDOWN_TICKS) {
        g_cam = 0; clog("camera guard: view gone, the picture may show again");
        /* page 410 in front again whatever the view left there (e.g. B1107 returning to page 20 Connect), so keys and L1 restore */
        if (g_live_disp && g_live_user) { g_cam_open = 1; g_live_disp_ms = mono_ms(); }
        if (g_cam_open && g_live_disp && g_live_user && g_app) host_trigger(g_app, EVENT_OPEN_CP);
        g_cam_open = 0;
    }
    return g_cam;
}
/* Focus (is_vis=0, shown=gained) or visibility (is_vis=1, shown=visible) of page 410 (1 on, 0 off, -1 unknown). These
 * events come on a thread of the plugin dispatcher's, not on the HMI thread (seen on B1009-500-1019C).
 * Returns 1 if handled by the camera/view guard (while a view is up or during its 2-tick cooldown).
 *  - display up: the view takes focus/visibility and gives it back, neither is MENU. libcicplay's flip thread hands the
 *    screen back (l1_auto); should the event be on the HMI thread, cam_tick() does it here.
 *  - display hidden or off: off/unknown is no return; on resumes (picture still waits for the view's end). */
static int cam_page_event(int shown, int is_vis) {
    if (!g_cam_b) return 0;
    int view = cam_view();
    if (!view && !g_cam) return 0;
    if (view) {
        if (g_live_disp && !g_cam) clog_val(is_vis ? "camera guard: page event under a view, application" : "camera guard: focus event under a view, application", cam_app());
        if (!auto_busy_control()) auto_request(0);   /* the guard needs the worker's ticks */
        if (g_iba_mgr && pthread_self() == g_iba_tid) cam_tick();   /* immediate hand-back on HMI thread */
    }
    if (!g_live_disp) return shown < 0 ? view : !shown;
    tilt_release(is_vis ? "page hidden" : "focus event");
    tui_keys_release(is_vis ? "page hidden" : "focus event");
    if (shown > 0 && g_cam_left && !g_live_user) {
        g_cam_left = 0; g_live_user = 1; g_focus_left = 0;
        screen_visible_sync();
        clog(is_vis ? "page 410 visible after the view -> resume CarPlay display"
                    : "focus back after the view -> resume CarPlay display");
    } else if (!shown && !view && g_live_user) {
        int app = cam_app();
        if (!is_vis || (app >= 0 && g_cam_app >= 0 && app != g_cam_app))
            cam_leave(is_vis ? "page 410 hidden after the view -> leave CarPlay display"
                             : "focus lost after the view -> leave CarPlay display");
    }
    return 1;
}
/* Our pages (410 and the main page) open over whatever is up, so not over a view: the open of 410 waits for its end
 * (cam_tick), the main page is left out (the view's own end shows what was under it). */
static void cam_event(void* app, unsigned e) {
    if (g_cam_b && (g_cam || cam_view())) {
        g_cam_open = e == EVENT_OPEN_CP;
        clog_val("camera guard: page event held back", (int)e); return;
    }
    g_cam_open = 0; host_trigger(app, e);
}
/* ---- the menu layer hidden under CarPlay, held, given back; the CIC's system log ---- */
/* Menu alpha 0 and the show list {CPL_L1_CID_NONE}, each followed by cicplay_l1_assert (a list without cid 28 disables
 * gf 6). menu_hold re-applies it at most every 500 ms only after HmiMain issues its own list (applyLayerSetup replaces
 * ours); unconditionally re-sending every 500 ms blanks L1 until the re-assert and causes a periodic black flash on
 * B1107-501-1121A. Falls back to periodic 500 ms re-assert if cicplay_l1_hmi_shows is absent.
 * Returns lmgrShowDisplayables' result (0 ok). */
static int menu_hide() {
    if (!g_menu_hidden) {
        g_menu_hidden = 1; g_menu_idx = -1;
        g_hmi_alpha = file_exists(CPL_POPUPS_ON) ? ALPHA_OPAQUE : 0;
        if (g_hmi_alpha) clog("popups.on: HMI menu layer kept over CarPlay");
        if (g_iba_mgr) {
            int i = menu_find_layer();
            unsigned long* vt = *(unsigned long**)g_iba_mgr;
            if (i >= 0 && vt[lm_slot(LM_SLOT_SET_ALPHA)] == iba_a(kIbaLmSetAlpha) && vt[lm_slot(LM_SLOT_GET_ALPHA)] == iba_a(kIbaLmGetAlpha)) {
                typedef int (*GetAlpha)(void*, unsigned, unsigned char*);
                typedef void (*SetAlpha)(void*, unsigned, unsigned);
                unsigned char a = ALPHA_OPAQUE; if (((GetAlpha)vt[lm_slot(LM_SLOT_GET_ALPHA)])(g_iba_mgr, (unsigned)i, &a)) g_menu_saved = a;
                ((SetAlpha)vt[lm_slot(LM_SLOT_SET_ALPHA)])(g_iba_mgr, (unsigned)i, (unsigned)g_hmi_alpha); g_menu_idx = i;
                if (g_cam_b && !g_cam_b->need_tuiv) {   /* committed now on B1107, or HmiMain's next update would replace our list */
                    typedef void* (*Draw)(); void* draw = ((Draw)iba_a(kIbaDrawGetter))();
                    typedef int (*Begin)(void*); typedef void (*End)(void*); typedef void (*Commit)(void*);
                    unsigned long* dvt = draw ? *(unsigned long**)draw : 0;
                    int d = dvt ? ((Begin)dvt[DRAW_SLOT_BEGIN])(draw) : 0;
                    ((Commit)vt[lm_slot(LM_SLOT_COMMIT)])(g_iba_mgr);
                    if (d == 1) ((End)dvt[DRAW_SLOT_END])(draw);
                }
            }
        }
    }
    LmgrShow f = lmgr_show_fn();
    if (g_cp_l1_hmi_shows) g_menu_hmi_seen = g_cp_l1_hmi_shows();
    /* libcicplay has shown this list already and HmiMain none since: not again, each list blanks L1 for a moment
       (its list is {29}: with popups.on ours is {0x100}, and libcicplay's own show is not armed then) */
    if (!g_hmi_alpha && g_cp_l1_auto_end && g_cp_l1_auto_end() == CPL_L1END_OURS) { clog("show list {29}: libcicplay's is up"); g_menu_last = mono_ms(); return 0; }
    int cids[1] = {menu_list_cid()}, rc = f ? f(cids, 1, 0) : -1;
    if (f) clog_val(g_hmi_alpha ? "show list {0x100} (the HMI over L1): rc" : "show list {29} (nothing of display 0 but L1): rc", rc);
    else clog("show list: lmgrShowDisplayables not found");
    if (f && rc == 0) g_cp_l1_assert("own show");
    g_menu_last = mono_ms();
    return rc;
}
enum { MENU_HOLD_MS = 500 };   /* menu_hold re-applies the list at most this often */
static void menu_hold(long now) {
    if (!g_menu_hidden || !g_lmgr_show || now - g_menu_last < MENU_HOLD_MS) return;
    if (g_cp_l1_hmi_shows) {
        unsigned long n = g_cp_l1_hmi_shows();
        if (n == g_menu_hmi_seen) return;      /* no list of HmiMain's since ours: ours is still the one shown */
        g_menu_hmi_seen = n;
    }
    g_menu_last = now; int cids[1] = {menu_list_cid()}; g_lmgr_show(cids, 1, 0); g_menu_reasserts++;
    g_cp_l1_assert("menu hold");
}
/* Every way the screen goes back to the HMI passes here first: L1 off and the capture bound back (idempotent). */
static void l1_release(const char* why) {
    if (!g_cp_l1_release) return;
    if (g_rgb_shown) clog(why);
    g_cp_l1_release(why);
    /* libcicplay had shown the first picture and no job of ours ran since: its list is taken back by the caller as our
       own would be. After the release, which disarms it: it cannot come up any more. */
    if (g_cp_l1_auto_end && g_cp_l1_auto_end() && !g_menu_hidden) {
        g_menu_hidden = 1; g_menu_idx = -1;
        clog("L1: the list libcicplay had put up is taken back");
    }
}
static void menu_restore() {
    l1_release("L1: screen back to the HMI -> capture bound back first");
    if (!g_menu_hidden) return;
    g_menu_hidden = 0;
    if (g_cam_b && (!g_cam_b->need_tuiv || cam_view())) {   /* a show list {256} would drop a camera's layer */
        cam_give_back();
        clog_val("HmiMain's own list re-applied, re-asserts", g_menu_reasserts);
        g_menu_reasserts = 0; g_menu_last = 0;
        return;
    }
    if (g_menu_idx >= 0 && g_iba_mgr) {
        unsigned long* vt = *(unsigned long**)g_iba_mgr;
        typedef void (*SetAlpha)(void*, unsigned, unsigned);
        ((SetAlpha)vt[lm_slot(LM_SLOT_SET_ALPHA)])(g_iba_mgr, (unsigned)g_menu_idx, g_menu_saved); g_menu_idx = -1;
    }
    LmgrShow f = lmgr_show_fn();
    if (f) { int cids[1] = {CPL_L1_CID_MENU}; f(cids, 1, 0); }
    clog_val("show list {0x100} after the L1 picture, re-asserts", g_menu_reasserts);
    g_menu_reasserts = 0; g_menu_last = 0;
}
/* The CIC's system log (dev-videoctrl: "vcap disabled", "standard changed", ...) into the
 * log folder, which the stick collects. One unreaped ksh per call (at stop only). */
static void slog_dump(const char* tag) {
    if (!g_logs) return;
    struct timespec t; clock_gettime(CLOCK_REALTIME, &t);
    clog_val("realtime s (sloginfo clock)", (int)t.tv_sec);
    char cmd[160]; unsigned n = put_str(cmd, 0, "sloginfo > " CPL_LOGDIR "/slog_");
    n = put_str(cmd, n, tag); n = put_str(cmd, n, ".txt 2>&1"); cmd[n] = 0;
    clog_val("sloginfo pid", spawnl(P_NOWAIT, "/bin/ksh", "ksh", "-c", cmd, (char*)0));
}
