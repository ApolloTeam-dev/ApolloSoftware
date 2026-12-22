
//#include "edition.h"
#ifndef VERSION_H
#define VERSION_H

#include <stdint.h>

#ifdef LE
#define LIMITED_EDITION
//#define APOLLOVNC_EDITION "LE"
#define APOLLOVNC_EDITION "XE"
#else
//#define APOLLOVNC_EDITION "FE"
#define APOLLOVNC_EDITION "XE"
#endif

// FORMAT MUST BE RESPECTED 100% TO MAKE IT WORK WITH LICENSE !!!
// => year and month: 2 digits, then A, B or R + number (one or more digits)
#define AVNC_YEAR 				 	"27"
#define AVNC_DOT					"."
#define AVNC_MONTH 					"01"
#define AVNC_SPACE					" "
#define AVNC_VERSION_AND_TYPE "A27" //"R1"

#define APOLLOVNC_VERSION_TAG   	"\0$VER:"
//#define APOLLOVNC_VERSION       	"26.04 A4 XE"
#define APOLLOVNC_VERSION			AVNC_YEAR AVNC_DOT AVNC_MONTH AVNC_SPACE AVNC_VERSION_AND_TYPE
#define APOLLOVNC_COPYRIGHT     	"- 2026 RedBug / ApolloTeam\0"
#define APOLLOVNC_LICENSE_VERSION	AVNC_YEAR AVNC_DOT AVNC_MONTH AVNC_SPACE AVNC_VERSION_AND_TYPE AVNC_SPACE APOLLOVNC_EDITION

uint32_t GetVersionYear(void);
uint32_t GetVersionMonth(void);
char GetVersionType(void);
void EditionPatchVersionString(uint8_t type);
uint8_t EditionGetVersionString(void);

#endif /* VERSION_H */
