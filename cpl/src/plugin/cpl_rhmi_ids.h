/* cpl_rhmi_ids.h: the RHMI model and event IDs that both CPPlugin.cpp (CPPlugin.so) and libcicplay's cpl_hmi.cpp
 * use. They must match CPPlugin.xml. CPPlugin.so's own ACTION_, PAGE_ and DATA_ IDs stay in CPPlugin.cpp.
 *
 * Only an enum, no storage: each includer puts it in its own anonymous namespace. The guard keeps the host-test build,
 * where CPPlugin.cpp includes cpl_hmi.cpp into one translation unit, from defining it twice. */
#ifndef CPL_RHMI_IDS_H
#define CPL_RHMI_IDS_H

enum {
    MODEL_STATUS = 382,
    MODEL_PHONE_LIST = 621,
    MODEL_PHONE_CONNECT = 628, MODEL_PHONE_MAIN = 629 /* raBoolModel */, MODEL_PHONE_REMOVE = 630,
    MODEL_PHONE_MAIN_TEXT = 636, MODEL_PHONE_DEL_LINE = 637, MODEL_PHONE_DEL_YES = 639, MODEL_PHONE_DEL_NO = 641,
    MODEL_PHONE_TITLE = 666,   /* the Phone page's title: the phone's name */
    MODEL_PAIR_TEXT = 653 /* an Info label: wraps */, MODEL_PAIR_CODE = 654, MODEL_PAIR_YES = 656, MODEL_PAIR_NO = 657,
    MODEL_ADD_TEXT = 661 /* an Info label: wraps */, MODEL_ADD_NEXT = 662,
    EVENT_OPEN_CP = 402, EVENT_MAIN = 406, EVENT_PHONES = 634, EVENT_PHONE = 635, EVENT_PHONE_DEL = 642,
    EVENT_PAIR = 658, EVENT_ADD = 664
};

#endif /* CPL_RHMI_IDS_H */
