/* vncdes.c - the DES of the VNC authentication (d3des by Richard Outerbridge,
 * as in zvnc4avnc/des.c, with 32 bit types so that it also works on 64 bit
 * Linux). Used by ApolloVNCConnect ("Test": the password check) and by
 * ApolloVNCServer (it checks the answer against ~/.vnc/passwd).
 */
#include <string.h>
#include <stdint.h>
#include "vncdes.h"

static void deskey(unsigned char *key, int edf);
static void cookey(uint32_t *raw1);
static void desfunc(uint32_t *block, uint32_t *keys);
static void usekey(register uint32_t *from);
static void des(unsigned char *inblock, unsigned char *outblock);
static void scrunch(unsigned char *outof, uint32_t *into);
static void unscrun(register uint32_t *outof, register unsigned char *into);

/* the VNC answer to a challenge: the 16 bytes encrypted with the password
 * (its first 8 characters) as the key */
void VncDesResponse(unsigned char *challenge, const char *password)
{
	unsigned char key[8];
	int i, l = (int)strlen(password);

	for (i = 0; i < 8; i++) key[i] = (i < l) ? (unsigned char)password[i] : 0;
	deskey(key, 0);
	for (i = 0; i < VNCDES_CHALLENGE; i += 8) des(challenge + i, challenge + i);
	memset(key, 0, sizeof(key));
}

/* the password from the 8 bytes of a ~/.vnc/passwd file (x11vnc -storepasswd:
 * encrypted with a fixed key); pw: 9 bytes */
void VncDesDecryptPasswd(const unsigned char *enc, char *pw)
{
	static unsigned char fixedkey[8] = { 23, 82, 107, 6, 35, 78, 88, 7 };
	unsigned char b[8];

	memcpy(b, enc, 8);
	deskey(fixedkey, 1);
	des(b, b);
	memcpy(pw, b, 8);
	pw[8] = 0;
	memset(b, 0, sizeof(b));
}

/* ~/.vnc/passwd as x11vnc -storepasswd writes it: the first 8 characters,
 * padded with zeros, encrypted with the fixed key */
void VncDesEncryptPasswd(const char *pw, unsigned char *enc)
{
	static unsigned char fixedkey[8] = { 23, 82, 107, 6, 35, 78, 88, 7 };
	unsigned char b[8];
	int i;

	for (i = 0; i < 8; i++) b[i] = (i < (int)strlen(pw)) ? (unsigned char)pw[i] : 0;
	deskey(fixedkey, 0);
	des(b, enc);
	memset(b, 0, sizeof(b));
}

static unsigned short bytebit[8]	= {
	01, 02, 04, 010, 020, 040, 0100, 0200 };

static uint32_t bigbyte[24] = {
	0x800000u,	0x400000u,	0x200000u,	0x100000u,
	0x80000u,	0x40000u,	0x20000u,	0x10000u,
	0x8000u,	0x4000u,	0x2000u,	0x1000u,
	0x800u, 	0x400u, 	0x200u, 	0x100u,
	0x80u,		0x40u,		0x20u,		0x10u,
	0x8L,		0x4L,		0x2L,		0x1L	};

static unsigned char pc1[56] = {
	56, 48, 40, 32, 24, 16,  8,	 0, 57, 49, 41, 33, 25, 17,
	 9,  1, 58, 50, 42, 34, 26,	18, 10,  2, 59, 51, 43, 35,
	62, 54, 46, 38, 30, 22, 14,	 6, 61, 53, 45, 37, 29, 21,
	13,  5, 60, 52, 44, 36, 28,	20, 12,  4, 27, 19, 11,  3 };

static unsigned char totrot[16] = {
	1,2,4,6,8,10,12,14,15,17,19,21,23,25,27,28 };

static unsigned char pc2[48] = {
	13, 16, 10, 23,  0,  4,  2, 27, 14,  5, 20,  9,
	22, 18, 11,  3, 25,  7, 15,  6, 26, 19, 12,  1,
	40, 51, 30, 36, 46, 54, 29, 39, 50, 44, 32, 47,
	43, 48, 38, 55, 33, 52, 45, 41, 49, 35, 28, 31 };

static void deskey(unsigned char *key, int edf)	/* Thanks to James Gillogly & Phil Karn! */
{
	register int i, j, l, m, n;
	unsigned char pc1m[56], pcr[56];
	uint32_t kn[32];

	for ( j = 0; j < 56; j++ )
	{
		l = pc1[j];
		m = l & 07;
		pc1m[j] = (key[l >> 3] & bytebit[m]) ? 1 : 0;
	}
	for( i = 0; i < 16; i++ )
	{
		if( edf == 1 )
			m = (15 - i) << 1;
		else
			m = i << 1;
		n = m + 1;
		kn[m] = kn[n] = 0u;
		for( j = 0; j < 28; j++ )
		{
			l = j + totrot[i];
			if( l < 28 ) pcr[j] = pc1m[l];
			else pcr[j] = pc1m[l - 28];
		}
		for( j = 28; j < 56; j++ )
		{
			l = j + totrot[i];
			if( l < 56 ) pcr[j] = pc1m[l];
			else pcr[j] = pc1m[l - 28];
		}
		for( j = 0; j < 24; j++ )
		{
			if( pcr[pc2[j]] ) kn[m] |= bigbyte[j];
			if( pcr[pc2[j+24]] ) kn[n] |= bigbyte[j];
		}
	}
	cookey(kn);
	return;
}

static void cookey(register uint32_t *raw1)
{
	register uint32_t *cook, *raw0;
	uint32_t dough[32];
	register int i;

	cook = dough;
	for( i = 0; i < 16; i++, raw1++ )
	{
		raw0 = raw1++;
		*cook	 = (*raw0 & 0x00fc0000u) << 6;
		*cook	|= (*raw0 & 0x00000fc0u) << 10;
		*cook	|= (*raw1 & 0x00fc0000u) >> 10;
		*cook++ |= (*raw1 & 0x00000fc0u) >> 6;
		*cook	 = (*raw0 & 0x0003f000u) << 12;
		*cook	|= (*raw0 & 0x0000003fL) << 16;
		*cook	|= (*raw1 & 0x0003f000u) >> 4;
		*cook++ |= (*raw1 & 0x0000003fL);
	}
	usekey(dough);
	return;
}

static uint32_t SP1[64] = {
	0x01010400u, 0x00000000u, 0x00010000u, 0x01010404L,
	0x01010004L, 0x00010404L, 0x00000004L, 0x00010000u,
	0x00000400u, 0x01010400u, 0x01010404L, 0x00000400u,
	0x01000404L, 0x01010004L, 0x01000000u, 0x00000004L,
	0x00000404L, 0x01000400u, 0x01000400u, 0x00010400u,
	0x00010400u, 0x01010000u, 0x01010000u, 0x01000404L,
	0x00010004L, 0x01000004L, 0x01000004L, 0x00010004L,
	0x00000000u, 0x00000404L, 0x00010404L, 0x01000000u,
	0x00010000u, 0x01010404L, 0x00000004L, 0x01010000u,
	0x01010400u, 0x01000000u, 0x01000000u, 0x00000400u,
	0x01010004L, 0x00010000u, 0x00010400u, 0x01000004L,
	0x00000400u, 0x00000004L, 0x01000404L, 0x00010404L,
	0x01010404L, 0x00010004L, 0x01010000u, 0x01000404L,
	0x01000004L, 0x00000404L, 0x00010404L, 0x01010400u,
	0x00000404L, 0x01000400u, 0x01000400u, 0x00000000u,
	0x00010004L, 0x00010400u, 0x00000000u, 0x01010004L };

static uint32_t SP2[64] = {
	0x80108020u, 0x80008000u, 0x00008000u, 0x00108020u,
	0x00100000u, 0x00000020u, 0x80100020u, 0x80008020u,
	0x80000020u, 0x80108020u, 0x80108000u, 0x80000000u,
	0x80008000u, 0x00100000u, 0x00000020u, 0x80100020u,
	0x00108000u, 0x00100020u, 0x80008020u, 0x00000000u,
	0x80000000u, 0x00008000u, 0x00108020u, 0x80100000u,
	0x00100020u, 0x80000020u, 0x00000000u, 0x00108000u,
	0x00008020u, 0x80108000u, 0x80100000u, 0x00008020u,
	0x00000000u, 0x00108020u, 0x80100020u, 0x00100000u,
	0x80008020u, 0x80100000u, 0x80108000u, 0x00008000u,
	0x80100000u, 0x80008000u, 0x00000020u, 0x80108020u,
	0x00108020u, 0x00000020u, 0x00008000u, 0x80000000u,
	0x00008020u, 0x80108000u, 0x00100000u, 0x80000020u,
	0x00100020u, 0x80008020u, 0x80000020u, 0x00100020u,
	0x00108000u, 0x00000000u, 0x80008000u, 0x00008020u,
	0x80000000u, 0x80100020u, 0x80108020u, 0x00108000u };

static uint32_t SP3[64] = {
	0x00000208L, 0x08020200u, 0x00000000u, 0x08020008L,
	0x08000200u, 0x00000000u, 0x00020208L, 0x08000200u,
	0x00020008L, 0x08000008L, 0x08000008L, 0x00020000u,
	0x08020208L, 0x00020008L, 0x08020000u, 0x00000208L,
	0x08000000u, 0x00000008L, 0x08020200u, 0x00000200u,
	0x00020200u, 0x08020000u, 0x08020008L, 0x00020208L,
	0x08000208L, 0x00020200u, 0x00020000u, 0x08000208L,
	0x00000008L, 0x08020208L, 0x00000200u, 0x08000000u,
	0x08020200u, 0x08000000u, 0x00020008L, 0x00000208L,
	0x00020000u, 0x08020200u, 0x08000200u, 0x00000000u,
	0x00000200u, 0x00020008L, 0x08020208L, 0x08000200u,
	0x08000008L, 0x00000200u, 0x00000000u, 0x08020008L,
	0x08000208L, 0x00020000u, 0x08000000u, 0x08020208L,
	0x00000008L, 0x00020208L, 0x00020200u, 0x08000008L,
	0x08020000u, 0x08000208L, 0x00000208L, 0x08020000u,
	0x00020208L, 0x00000008L, 0x08020008L, 0x00020200u };

static uint32_t SP4[64] = {
	0x00802001L, 0x00002081L, 0x00002081L, 0x00000080u,
	0x00802080u, 0x00800081L, 0x00800001L, 0x00002001L,
	0x00000000u, 0x00802000u, 0x00802000u, 0x00802081L,
	0x00000081L, 0x00000000u, 0x00800080u, 0x00800001L,
	0x00000001L, 0x00002000u, 0x00800000u, 0x00802001L,
	0x00000080u, 0x00800000u, 0x00002001L, 0x00002080u,
	0x00800081L, 0x00000001L, 0x00002080u, 0x00800080u,
	0x00002000u, 0x00802080u, 0x00802081L, 0x00000081L,
	0x00800080u, 0x00800001L, 0x00802000u, 0x00802081L,
	0x00000081L, 0x00000000u, 0x00000000u, 0x00802000u,
	0x00002080u, 0x00800080u, 0x00800081L, 0x00000001L,
	0x00802001L, 0x00002081L, 0x00002081L, 0x00000080u,
	0x00802081L, 0x00000081L, 0x00000001L, 0x00002000u,
	0x00800001L, 0x00002001L, 0x00802080u, 0x00800081L,
	0x00002001L, 0x00002080u, 0x00800000u, 0x00802001L,
	0x00000080u, 0x00800000u, 0x00002000u, 0x00802080u };

static uint32_t SP5[64] = {
	0x00000100u, 0x02080100u, 0x02080000u, 0x42000100u,
	0x00080000u, 0x00000100u, 0x40000000u, 0x02080000u,
	0x40080100u, 0x00080000u, 0x02000100u, 0x40080100u,
	0x42000100u, 0x42080000u, 0x00080100u, 0x40000000u,
	0x02000000u, 0x40080000u, 0x40080000u, 0x00000000u,
	0x40000100u, 0x42080100u, 0x42080100u, 0x02000100u,
	0x42080000u, 0x40000100u, 0x00000000u, 0x42000000u,
	0x02080100u, 0x02000000u, 0x42000000u, 0x00080100u,
	0x00080000u, 0x42000100u, 0x00000100u, 0x02000000u,
	0x40000000u, 0x02080000u, 0x42000100u, 0x40080100u,
	0x02000100u, 0x40000000u, 0x42080000u, 0x02080100u,
	0x40080100u, 0x00000100u, 0x02000000u, 0x42080000u,
	0x42080100u, 0x00080100u, 0x42000000u, 0x42080100u,
	0x02080000u, 0x00000000u, 0x40080000u, 0x42000000u,
	0x00080100u, 0x02000100u, 0x40000100u, 0x00080000u,
	0x00000000u, 0x40080000u, 0x02080100u, 0x40000100u };

static uint32_t SP6[64] = {
	0x20000010u, 0x20400000u, 0x00004000u, 0x20404010u,
	0x20400000u, 0x00000010u, 0x20404010u, 0x00400000u,
	0x20004000u, 0x00404010u, 0x00400000u, 0x20000010u,
	0x00400010u, 0x20004000u, 0x20000000u, 0x00004010u,
	0x00000000u, 0x00400010u, 0x20004010u, 0x00004000u,
	0x00404000u, 0x20004010u, 0x00000010u, 0x20400010u,
	0x20400010u, 0x00000000u, 0x00404010u, 0x20404000u,
	0x00004010u, 0x00404000u, 0x20404000u, 0x20000000u,
	0x20004000u, 0x00000010u, 0x20400010u, 0x00404000u,
	0x20404010u, 0x00400000u, 0x00004010u, 0x20000010u,
	0x00400000u, 0x20004000u, 0x20000000u, 0x00004010u,
	0x20000010u, 0x20404010u, 0x00404000u, 0x20400000u,
	0x00404010u, 0x20404000u, 0x00000000u, 0x20400010u,
	0x00000010u, 0x00004000u, 0x20400000u, 0x00404010u,
	0x00004000u, 0x00400010u, 0x20004010u, 0x00000000u,
	0x20404000u, 0x20000000u, 0x00400010u, 0x20004010u };

static uint32_t SP7[64] = {
	0x00200000u, 0x04200002L, 0x04000802L, 0x00000000u,
	0x00000800u, 0x04000802L, 0x00200802L, 0x04200800u,
	0x04200802L, 0x00200000u, 0x00000000u, 0x04000002L,
	0x00000002L, 0x04000000u, 0x04200002L, 0x00000802L,
	0x04000800u, 0x00200802L, 0x00200002L, 0x04000800u,
	0x04000002L, 0x04200000u, 0x04200800u, 0x00200002L,
	0x04200000u, 0x00000800u, 0x00000802L, 0x04200802L,
	0x00200800u, 0x00000002L, 0x04000000u, 0x00200800u,
	0x04000000u, 0x00200800u, 0x00200000u, 0x04000802L,
	0x04000802L, 0x04200002L, 0x04200002L, 0x00000002L,
	0x00200002L, 0x04000000u, 0x04000800u, 0x00200000u,
	0x04200800u, 0x00000802L, 0x00200802L, 0x04200800u,
	0x00000802L, 0x04000002L, 0x04200802L, 0x04200000u,
	0x00200800u, 0x00000000u, 0x00000002L, 0x04200802L,
	0x00000000u, 0x00200802L, 0x04200000u, 0x00000800u,
	0x04000002L, 0x04000800u, 0x00000800u, 0x00200002L };

static uint32_t SP8[64] = {
	0x10001040u, 0x00001000u, 0x00040000u, 0x10041040u,
	0x10000000u, 0x10001040u, 0x00000040u, 0x10000000u,
	0x00040040u, 0x10040000u, 0x10041040u, 0x00041000u,
	0x10041000u, 0x00041040u, 0x00001000u, 0x00000040u,
	0x10040000u, 0x10000040u, 0x10001000u, 0x00001040u,
	0x00041000u, 0x00040040u, 0x10040040u, 0x10041000u,
	0x00001040u, 0x00000000u, 0x00000000u, 0x10040040u,
	0x10000040u, 0x10001000u, 0x00041040u, 0x00040000u,
	0x00041040u, 0x00040000u, 0x10041000u, 0x00001000u,
	0x00000040u, 0x10040040u, 0x00001000u, 0x00041040u,
	0x10001000u, 0x00000040u, 0x10000040u, 0x10040000u,
	0x10040040u, 0x10000000u, 0x00040000u, 0x10001040u,
	0x00000000u, 0x10041040u, 0x00040040u, 0x10000040u,
	0x10040000u, 0x10001000u, 0x10001040u, 0x00000000u,
	0x10041040u, 0x00041000u, 0x00041000u, 0x00001040u,
	0x00001040u, 0x00040040u, 0x10000000u, 0x10041000u };

static void desfunc(register uint32_t *block, register uint32_t *keys)
{
	register uint32_t fval, work, right, leftt;
	register int round;

	leftt = block[0];
	right = block[1];
	work = ((leftt >> 4) ^ right) & 0x0f0f0f0fL;
	right ^= work;
	leftt ^= (work << 4);
	work = ((leftt >> 16) ^ right) & 0x0000ffffL;
	right ^= work;
	leftt ^= (work << 16);
	work = ((right >> 2) ^ leftt) & 0x33333333L;
	leftt ^= work;
	right ^= (work << 2);
	work = ((right >> 8) ^ leftt) & 0x00ff00ffL;
	leftt ^= work;
	right ^= (work << 8);
	right = ((right << 1) | ((right >> 31) & 1L)) & 0xffffffffL;
	work = (leftt ^ right) & 0xaaaaaaaaL;
	leftt ^= work;
	right ^= work;
	leftt = ((leftt << 1) | ((leftt >> 31) & 1L)) & 0xffffffffL;

	for( round = 0; round < 8; round++ ) {
		work  = (right << 28) | (right >> 4);
		work ^= *keys++;
		fval  = SP7[ work		 & 0x3fL];
		fval |= SP5[(work >>  8) & 0x3fL];
		fval |= SP3[(work >> 16) & 0x3fL];
		fval |= SP1[(work >> 24) & 0x3fL];
		work  = right ^ *keys++;
		fval |= SP8[ work		 & 0x3fL];
		fval |= SP6[(work >>  8) & 0x3fL];
		fval |= SP4[(work >> 16) & 0x3fL];
		fval |= SP2[(work >> 24) & 0x3fL];
		leftt ^= fval;
		work  = (leftt << 28) | (leftt >> 4);
		work ^= *keys++;
		fval  = SP7[ work		 & 0x3fL];
		fval |= SP5[(work >>  8) & 0x3fL];
		fval |= SP3[(work >> 16) & 0x3fL];
		fval |= SP1[(work >> 24) & 0x3fL];
		work  = leftt ^ *keys++;
		fval |= SP8[ work		 & 0x3fL];
		fval |= SP6[(work >>  8) & 0x3fL];
		fval |= SP4[(work >> 16) & 0x3fL];
		fval |= SP2[(work >> 24) & 0x3fL];
		right ^= fval;
		}

	right = (right << 31) | (right >> 1);
	work = (leftt ^ right) & 0xaaaaaaaaL;
	leftt ^= work;
	right ^= work;
	leftt = (leftt << 31) | (leftt >> 1);
	work = ((leftt >> 8) ^ right) & 0x00ff00ffL;
	right ^= work;
	leftt ^= (work << 8);
	work = ((leftt >> 2) ^ right) & 0x33333333L;
	right ^= work;
	leftt ^= (work << 2);
	work = ((right >> 16) ^ leftt) & 0x0000ffffL;
	leftt ^= work;
	right ^= (work << 16);
	work = ((right >> 4) ^ leftt) & 0x0f0f0f0fL;
	leftt ^= work;
	right ^= (work << 4);
	*block++ = right;
	*block = leftt;

	return;
}

static uint32_t KnL[32] = { 0u };

static void usekey(register uint32_t *from)
{
	register uint32_t *to, *endp;

	to = KnL, endp = &KnL[32];
	while( to < endp )
		*to++ = *from++;
}

static void des(unsigned char *inblock, unsigned char *outblock)
{
	uint32_t work[2];

	scrunch(inblock, work);
	desfunc(work, KnL);
	unscrun(work, outblock);
}

static void scrunch(register unsigned char *outof, register uint32_t *into)
{
	*into	 = (*outof++ & 0xffu) << 24;
	*into	|= (*outof++ & 0xffu) << 16;
	*into	|= (*outof++ & 0xffu) << 8;
	*into++ |= (*outof++ & 0xffu);
	*into	 = (*outof++ & 0xffu) << 24;
	*into	|= (*outof++ & 0xffu) << 16;
	*into	|= (*outof++ & 0xffu) << 8;
	*into	|= (*outof   & 0xffu);
}

static void unscrun(register uint32_t *outof, register unsigned char *into)
{
	*into++ = (*outof >> 24) & 0xffu;
	*into++ = (*outof >> 16) & 0xffu;
	*into++ = (*outof >>  8) & 0xffu;
	*into++ =  *outof++	 & 0xffu;
	*into++ = (*outof >> 24) & 0xffu;
	*into++ = (*outof >> 16) & 0xffu;
	*into++ = (*outof >>  8) & 0xffu;
	*into	=  *outof	 & 0xffu;
}

