#ifndef NT_VERSION_H
#define NT_VERSION_H

/* The published version: shown on the title screen and compared with the server's /v1/version.
   Raise both here, the CIA number in tools/make_cia.ps1 and LATEST_VERSION in server/worker.js together. */
#define NT_VERSION_NAME "V5.1"
#define NT_VERSION_CODE 501 /* major * 100 + minor */

#endif
