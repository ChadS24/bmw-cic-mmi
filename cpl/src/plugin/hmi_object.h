/* HmiMain's objects, messages, TerminalUI keys and applications as the plugin's hooks read them (32-bit, Itanium C++
 * ABI), where its code lies, and the FNV-1a constants of the fingerprints. Shared by cpl_hmi.cpp's parts, CPPlugin.cpp
 * and the plain C headers (cicplay.c reaches it through dark_mode.h); nothing but numbers, and no storage:
 * values that do not fit an int are #defines, so a C file that uses none of them is not warned of unused ones. */
#ifndef CPL_HMI_OBJECT_H
#define CPL_HMI_OBJECT_H

/* An object's vptr points past the first two words of its _ZTV symbol (offset-to-top and typeinfo), 8 bytes in. */
enum { VTABLE_HEAD_WORDS = 2, VTABLE_HEAD_BYTES = 8 };
/* A property's message handler (a class nested in a proxy, e.g. CPxyVehicle::CClampStatus): entry 8 of its _ZTV
 * symbol, the symbol + 32 bytes. Not the proxy's own vtable. */
enum { PROP_HANDLER_SLOT = 8 };
/* A property's own request to be told of changes (what its first listener would call): vtable entry 15. */
enum { PROP_SLOT_NOTIFY = 15 };
/* A proxy (CPxy*): its state at +88, 2 connected; its link at +52 (0: none). */
enum { PROXY_STATE_AT = 88, PROXY_CONNECTED = 2, PROXY_LINK_AT = 52 };
/* A message (one HmiMain made, or one a handler is given): the device's address at +2, the block at +4 and its
 * instance at +5, the function at +6 (two bytes), the operation at +8; its data is a CHmiBufferStream at +12.
 * Operation 0x0c (12) is a status. */
enum { MSG_DEVICE_AT = 2, MSG_BLOCK_AT = 4, MSG_INSTANCE_AT = 5, MSG_FKT_AT = 6, MSG_OP_AT = 8, MSG_STREAM_AT = 12,
       MSG_OP_STATUS = 0x0c };
/* The CIC's TerminalUI key codes: the hardkeys (handleKeyCode's keyCode; cpl_buttons.h cpl_button_from_tui_key) and
 * the keys only CarPlay's page gets (8 push, 9 north, 10 south, 11 west, 12 east, 13/14 rotary, 2 back; the rotary's 13
 * goes to the phone as +steps, 14 as -steps: cpl_hmi.cpp cp_forward_key). */
enum {
    CIC_KEY_MENU   = 1,
    CIC_KEY_BACK   = 2,
    CIC_KEY_OPTION = 3,
    CIC_KEY_MEDIA  = 4,   /* CD / MEDIA hardkey */
    CIC_KEY_RADIO  = 5,   /* RADIO hardkey */
    CIC_KEY_TEL    = 6,   /* TEL hardkey */
    CIC_KEY_NAV    = 7,   /* NAV hardkey */
    CIC_KEY_PUSH   = 8,
    CIC_KEY_NORTH  = 9, CIC_KEY_SOUTH = 10, CIC_KEY_WEST = 11, CIC_KEY_EAST = 12,
    CIC_KEY_ROTARY_PLUS = 13, CIC_KEY_ROTARY_MINUS = 14
};
/* A TerminalUI key event as page 410 gets it (CPPlugin.cpp hands the values on): field 11 the key in its low 16 bits
 * and the detents in its high 16, field 12 != 0 down; a focus event: parameter 4 (bool), 1 gained, 0 lost. */
enum { TUI_FIELDS = 16, TUI_FIELD_FOCUS = 4, TUI_FIELD_KEY = 11, TUI_FIELD_DOWN = 12,
       TUI_KEY_MASK = 0xffff, TUI_DETENTS_SHIFT = 16 };
/* HmiMain's applications (CHmiApplicationManager's active application): 11..13 the parking / PDC / rear / top view,
 * side view and night vision; 15 the CIC Main Menu (setActiveApp(15)). */
enum { CIC_APP_VIEW_FIRST = 11, CIC_APP_VIEW_LAST = 13, CIC_APP_MAINMENU = 15 };
/* HmiMain's code: linked at 0x08040000 (its ELF header and program headers, the first PT_LOAD), its text below
 * 0x0a000000; plugins' hooks are in shared libraries, outside it (ptt_stock.h). */
#define HMI_CODE_LO 0x08000000UL
#define HMI_LINK_ADDR 0x08040000UL
#define HMI_CODE_HI 0x0a000000UL
/* FNV-1a (32 bits), the fingerprints of HmiMain's code and the plugin's own signatures. */
#define FNV1A_BASIS 2166136261u
#define FNV1A_PRIME 16777619u

#endif
