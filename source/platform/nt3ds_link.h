#ifndef NT3DS_LINK_H
#define NT3DS_LINK_H

#include "nt3ds_uds.h"

/* The co-op link, whichever it is. The game talks to this; behind it are the local wireless (Hito 12) and the
   internet relay (Hito 14), with the same operations. */
bool nt_link_select(bool online);      /* false if the network could not be started */
bool nt_link_online(void);
/* Local: these finish before returning. Online: they only start the work on a second thread, so the screen keeps
   drawing; true means started, and nt_link_job reports the outcome. */
bool nt_link_host(const char *name);
void nt_link_private(bool hidden);       /* online: the next room hosted is joined by code only */
size_t nt_link_scan(NtUdsRoom *rooms, size_t max); /* local only */
bool nt_link_scan_start(void);                     /* online only; then nt_link_rooms */
size_t nt_link_rooms(NtUdsRoom *rooms, size_t max);
bool nt_link_join_room(size_t index);
bool nt_link_join_code(const char *typed); /* online only */
typedef enum NtLinkJob { NT_LINK_JOB_NONE = 0, NT_LINK_JOB_HOST, NT_LINK_JOB_LIST, NT_LINK_JOB_JOIN } NtLinkJob;
int nt_link_job(NtLinkJob *kind); /* 0: nothing finished; 1: it worked; -1: it did not. Reported once. */
const char *nt_link_code(void);            /* the room code, or "" */
unsigned nt_link_list_ms(void);            /* online: how long the relay took to send the list; 0 if unknown */
unsigned nt_link_room_ms(size_t index);    /* online: that host's ping to the relay; 0 if unknown */
unsigned nt_link_ping(void);               /* ms to the relay; 0 if unknown */
bool nt_link_away(void);                   /* the other player dropped and is being waited for */
const char *nt_link_problem(bool english); /* why the last operation failed, or NULL */
NtUdsState nt_link_poll(void);
size_t nt_link_recv(uint8_t *buf, size_t capacity);
bool nt_link_send(const uint8_t *buf, size_t size);
void nt_link_stop(void);                   /* leaves the room */
void nt_link_exit(void);                   /* frees the sockets, at the end of the program */
const char *nt_link_trace(void);           /* the last network step and its error, for diagnosis */

#endif
