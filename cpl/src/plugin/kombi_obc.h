/* The phone's arrival time and distance in the instrument cluster's on-board computer, as BMW's navigation gives it its own.
 *
 * Read in CicHighEceUsaSecond, class CPNaviL6RI_RouteList. The cluster is MOST function block 0xE0 ("KombiInterface",
 * 0x0853fc98; instance 0, or 1 for a car coded vKOMBI_LOW). Both messages are operation 0 (Set):
 *  - function 0x517, CalculatedNaviKI (onRG_TimeToNextDestinationUpdate, 0x0858b534): hour, minute, 0 ("AmPm not used"),
 *    1 ("the distance is calculated by the navigation"), a byte each. The time is the ARRIVAL's: the navigation adds its
 *    minutes to the destination to the cluster's own clock (function ShowTimeDate) and sends hour 0..23 and minute.
 *  - function 0x505, OperationBordcomputer (onRG_DistanceToNextDestinationUpdate, 0x0858bd04): position 0 (two bytes),
 *    0x0e, 0x0e ("on-board computer 1 and 2: no change"), 2 ("limit: no action"), the distance in whole kilometres (two
 *    bytes: its metres / 1000), 4094 (two bytes, "set limit"), 0x0e ("stop watch: no change"), 2 ("memo: no action").
 *    Without a destination the navigation's distance is 0xffffffff (the same handler compares with it to stop
 *    following the cluster's range), and it sends what that makes: 0xffffffff / 1000 cut to two bytes, 0x8937.
 *    Nothing else takes the distance back: the route guidance state (0x0858c1f4) sends the cluster nothing.
 * Nothing in that class takes the arrival time back; what the cluster does with it then is not known.
 * Both go only while the cluster's block is connected (processLogDevEvent, 0x0858c2d0), and the clock (function 0x515)
 * is what that class was told last ("Current Time: %u:%u", 0x0858b394).
 * Sent here through HmiMain's own proxy of the cluster (cpl_hmi_obc.inc); with CPLSET/arrival.on. */
#ifndef CPL_KOMBI_OBC_H
#define CPL_KOMBI_OBC_H

enum { OBC_FBLOCK = 0xE0, OBC_FKT_ARRIVAL = 0x517, OBC_FKT_OPERATION = 0x505,
       OBC_NO_DISTANCE = 0x8937,      /* (0xffffffff / 1000) & 0xffff: what BMW's code sends without a destination */
       OBC_KM_MOST = 0x8936,          /* a real distance stays below that */
       OBC_TIME_BYTES = 4, OBC_DISTANCE_BYTES = 11,
       OBC_NO_CHANGE = 0x0e, OBC_NO_ACTION = 2, OBC_SET_LIMIT = 4094 };   /* OperationBordcomputer's parameters (above) */

/* The arrival's clock time: the cluster's own time plus what the phone says is left, to the minute. 0: none (no time
 * left told, or a clock that is none). */
static int obc_arrival(int now_hour, int now_minute, long left_s, int* hour, int* minute) {
    if (left_s < 0 || now_hour < 0 || now_hour > 23 || now_minute < 0 || now_minute > 59) return 0;
    long minutes = (left_s + 30) / 60 + now_minute;
    *minute = (int)(minutes % 60);
    *hour = (int)((now_hour + minutes / 60) % 24);
    return 1;
}
/* Whole kilometres of the metres left, as BMW's navigation cuts them; -1: not told. */
static int obc_km(long left_m) {
    if (left_m < 0) return -1;
    long km = left_m / 1000;
    return (int)(km > OBC_KM_MOST ? OBC_KM_MOST : km);
}
/* The two messages' parameters, in the order they go. */
static unsigned obc_time_bytes(unsigned char* b, int hour, int minute) {
    b[0] = (unsigned char)hour; b[1] = (unsigned char)minute; b[2] = 0; b[3] = 1;
    return OBC_TIME_BYTES;
}
static unsigned obc_distance_bytes(unsigned char* b, unsigned km) {
    b[0] = 0; b[1] = 0;                                    /* position */
    b[2] = OBC_NO_CHANGE; b[3] = OBC_NO_CHANGE; b[4] = OBC_NO_ACTION;                    /* on-board computer 1, 2: no change; limit: no action */
    b[5] = (unsigned char)(km >> 8); b[6] = (unsigned char)km;
    b[7] = OBC_SET_LIMIT >> 8; b[8] = OBC_SET_LIMIT & 0xff;                  /* set limit */
    b[9] = OBC_NO_CHANGE; b[10] = OBC_NO_ACTION;                                /* stop watch: no change; memo: no action */
    return OBC_DISTANCE_BYTES;
}
#endif
