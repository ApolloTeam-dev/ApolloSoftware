
#include "version.h"

#include <stdlib.h>
#include <string.h>

char APOLLOVNC_VERSION_STR[] = APOLLOVNC_VERSION_TAG " ApolloVNCClient " APOLLOVNC_VERSION " " APOLLOVNC_EDITION " " APOLLOVNC_COPYRIGHT " ";
char APOLLOVNC_VERSION_STR_RAW[] = APOLLOVNC_LICENSE_VERSION;

/* position of the edition ("XE") in both strings: the length of the version
 * may vary (A9, A10) */
#define EDITION_POS_RAW	(sizeof(APOLLOVNC_VERSION " ") - 1)
#define EDITION_POS		(sizeof(APOLLOVNC_VERSION_TAG " ApolloVNCClient ") - 1 + EDITION_POS_RAW)

uint32_t GetVersionYear(void)
{
	char year[10];
	strncpy(year, &APOLLOVNC_VERSION_STR_RAW[0], 2); 
	//printf("str: %s year: %s\n", APOLLOVNC_VERSION_STR, year);
	return atoi(year) + 2000;
}

uint32_t GetVersionMonth(void)
{
	char month[10];
	strncpy(month, &APOLLOVNC_VERSION_STR_RAW[3], 2);
	return atoi(month);
}

char GetVersionType(void)
{
	return APOLLOVNC_VERSION_STR_RAW[6]; // add tag + title length
}

void EditionPatchVersionString(uint8_t type)
{
	APOLLOVNC_VERSION_STR_RAW[EDITION_POS_RAW] = type;
	APOLLOVNC_VERSION_STR[EDITION_POS] = type;
}

uint8_t EditionGetVersionString(void)
{
	return APOLLOVNC_VERSION_STR_RAW[EDITION_POS_RAW];
}

