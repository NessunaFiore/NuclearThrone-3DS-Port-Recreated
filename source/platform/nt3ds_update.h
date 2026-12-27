#ifndef NT3DS_UPDATE_H
#define NT3DS_UPDATE_H

/* In-app update of the installed CIA, on its own thread. The method follows 3ds-recorder by
   BolgarMaxym97 (MIT, third_party/sha256/LICENSE): the Worker passes the GitHub release through over
   plain HTTP, the CIA streams into AM, and it is only committed after the signed size and sha256 match. */
#include <stdbool.h>
#include <stdint.h>

typedef enum NtUpState {
    NT_UP_IDLE, NT_UP_CHECKING, NT_UP_DOWNLOADING,
    NT_UP_READY,  /* downloaded and verified: nt3ds_update_commit() installs it */
    NT_UP_DONE, NT_UP_FAILED
} NtUpState;

typedef enum NtUpError { NT_UP_OK, NT_UP_NET, NT_UP_SERVER, NT_UP_SPACE, NT_UP_CHECK, NT_UP_INSTALL } NtUpError;

bool nt3ds_update_start(uint32_t current_version);
NtUpState nt3ds_update_state(void);
NtUpError nt3ds_update_error(void);
void nt3ds_update_progress(uint32_t *done, uint32_t *total); /* bytes */
bool nt3ds_update_commit(void);  /* from NT_UP_READY; call once nothing else reads romfs */
void nt3ds_update_request_cancel(void); /* asks the thread to stop, without waiting */
void nt3ds_update_cancel(void);  /* waits, discards and discards a partial install and returns to IDLE */

#endif
