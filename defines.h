#ifndef DEFINES_H
#define DEFINES_H

// Active display. Defaults to the IV-4 (Ameise). Override at build time:
//   DISPLAY=IV6 tools/build.sh
#if !defined(DISPLAYTYPE_IV4) && !defined(DISPLAYTYPE_IV6) && !defined(DISPLAYTYPE_IV12)
#define DISPLAYTYPE_IV4
#endif

#define PORT 80
#define _TIMERINTERRUPT_LOGLEVEL_ 0
#define DEBUGMODE 0
#define SERIALONLYMODE 0

#endif