
/* nrle stands for "new run-length encoding" 
 * and replaces xrle used in previous version
 */
 
#include "nrle.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

uint32_t stats[3];
uint32_t maxvalue=0;

__inline uint32_t encode_value_l2h(uint8_t *d, uint32_t value)
{
	/* l2h = low to high = least significant bits in 1st byte */
	
	uint32_t r = 1;
	uint32_t mask;
	uint32_t shift = 5;
	
	do
	{
		mask = ((uint32_t)1<<shift)-1;
		*d |= (uint8_t) value & mask;
		value >>= shift;
		
		if (value)
		{
			r++;
			*d |= (uint8_t)1<<shift;
		}
		
		d++;
		*d=0;
		if (shift==5) shift = 7;
		
	} while (value);
	
	return r;
}

__inline uint32_t decode_value_l2h(unsigned char *s, uint32_t *v)
{
	/* l2h = low to high = least significant bits in 1st byte */
	
	uint32_t mask;
	uint32_t link;
	uint32_t shift=5;
	uint32_t totshift=0;
	uint32_t r=1;
	uint32_t next;
	
	*v = 0;
	
	do
	{	
		link = 1<<shift;
		mask = link-1;
		
		*v |= (*s & mask) << totshift;
		
		totshift += shift;
		if (shift==5) shift=7;
		
		next = *s & link;
		
		if (next)
		{
			s++;
			r++;
		}
				
	} while (next);

	return r;
}

/***********************************************************************************/
/**************************** OPTIMIZED FUNCTION ***********************************/
/***********************************************************************************/

uint32_t onsrle(uint8_t *s1, uint8_t *s2, uint8_t *m3, uint8_t *d4, int n)
{
	/* s1 = source to compress
	 * s2 = data to compare to (null = "classic" rle without comparison)
	 * m3 = mark identical, repeating or verbatim chars
	 * d4 = destination
	 * n = number of bytes
	 */
	 
	int ps, pd;		// position source vs position destination
	int count;
	int n2=n-2;
	int n1=n-1;
	
	/* encode data:
	 * byte 1:
	 * - bits 7-6: 		type (0-2 as above, 3 = reserved)
	 * - bit 5:			0 = no additional byte
	 * - bits 4-0:		value (= maximum 32 repetitions/copies/skips with bit 5 = 0)
	 *
	 * byte 2:
	 * - bit 7:			0 = no additional byte
	 * - bits 6-0:		7 additional bits for value (= 12 bits = maximum of 4096 repetitions/copies/skips)
	 * 
	 * byte 3:	
	 * - bit 7:			0 = no additional byte	
	 * - bits 6-0 		7 additional bits for value (= 19 bits = 524'288 repetitions/copies/skips)
	 *
	 * byte 4:
	 * - bit 7:			unused
	 * - bits 6-0:		7 additional bits for value (= 26 bits = 67'108'864 repetitions/copies/skips)
	 *
	 * byte 5:			data to repeat (optional, only for repeating)
	 */

#define DTA3	(ps<=n3)
#define DTA2	(ps<=n2)
#define DTA1	(ps<=n1)

#define DTA3C	(ps+count<=n3)
#define DTA2C	(ps+count<=n2)
#define DTA1C  	(ps+count<=n1)

#define SKP(p)  ((s2) && (s1[ps+p]==s2[ps+p]))
#define REP(p)	(s1[ps]==s1[ps+p])
#define NREP(p) (s1[ps+p]==s1[ps+p+1])

#define SKP1    (DTA1 && SKP(0))
#define SKP2    (DTA2 && SKP(0) && SKP(1))

#define REP2	(DTA2 && REP(1))
#define REP3	(DTA3 && REP(1) && REP(2))
	
	ps = pd = 0;
	
	while (ps<n)
	{
	
		if (SKP1)
		{
			/* skip */
			
			count = 1;
			
			while (DTA1C && SKP(count)) count++;
			
			d4[pd] = (uint8_t)1<<6; 
			pd += encode_value_l2h(d4+pd, count);
			ps += count;
		}
		else if (REP2)
		{
			/* repeat */
			
			count = 2;
			while (DTA1C && REP(count)) count++;
			
			d4[pd] = (uint8_t)2<<6; //m<<6; 
			pd += encode_value_l2h(d4+pd, count);
			d4[pd++]=s1[ps];
			ps += count;
		}
		else 
		{
			/* verbatim */
			
			count=1;
			
			while (!
				  (
					(DTA1C && SKP(count))
					|| 
					(DTA2C && NREP(count))
				  ))
			{
				if (ps+count>n1) break;
				count++;
			}
			
			d4[pd] = (uint8_t)0; 
			pd += encode_value_l2h(d4+pd, count);
			while (count--)
			{
				d4[pd++]=s1[ps++];
			}
		}
	}
	
	return (uint32_t)pd;
}

/**********************************************************************************************/

uint32_t nsrle(char *s1, char *s2, char *m3, char *d4, int n)
{
	/* s1 = source to compress
	 * s2 = data to compare to (null = "classic" rle without comparison)
	 * m3 = mark identical, repeating or verbatim chars
	 * d4 = destination
	 * n = number of bytes
	 */
	 
	int i, j;
	char c;
	int ic=0, rc; 	// identical count vs repetition count vs skip count
	int ps, pd;		// position source vs position destination
	int count;
	uint8_t m; 
	
	/* mark identical bytes in destination 
	 * and make sure there are at least
	 * 3 identical ones in a row
	 */
	if (s2)
	{
		/* mark identical bytes */
		for (i=0; i<n; i++)
		{
			if (s1[i] == s2[i])
			{ 
				m3[i] = 1;		// 1 == identical
				ic++;
			}
			else
			{
				m3[i] = 0;
				if (ic<3)
				{
					for (j=0; j<ic; j++)
					{
						m3[i-j-1]=0;
					}
				}
				ic=0;
			}
		}
	} else memset(m3,0,n);
	
	/* mark repetitions */
	rc = 0;
	for (i=0; i<n; i++)
	{
		if (!m3[i])
		{
			if (rc == 0) c = s1[i];
			
			if (s1[i] == c) rc++; 
			else
			{
				/* repetition interrupted by different char */
				if (rc >= 2)
				{
					for (j=0; j<rc; j++)
					{
						m3[i-j-1] = 2; 		// repetition
					}
				}
				rc = 0;
			}
		}
		else if (rc)
		{
			/* repetition interrupted by skip marker (= 1 in m3) */
			if (rc >= 2)
			{
				for (j=0; j<rc; j++)
				{
					m3[i-j-1] = 2; 		// repetition
				}
			}
			rc = 0;
		}		
	}
	
	/* the data in m3 is now prepared:
	 * 0 = must be copied verbatim (= non repeating chars)
	 * 1 = skip (source and destination are identical)
	 * 2 = repeating chars
	 */
	
	/* encode data:
	 * byte 1:
	 * - bits 7-6: 		type (0-2 as above, 3 = reserved)
	 * - bit 5:			0 = no additional byte
	 * - bits 4-0:		value (= maximum 32 repetitions/copies/skips with bit 5 = 0)
	 *
	 * byte 2:
	 * - bit 7:			0 = no additional byte
	 * - bits 6-0:		7 additional bits for value (= 12 bits = maximum of 4096 repetitions/copies/skips)
	 * 
	 * byte 3:	
	 * - bit 7:			0 = no additional byte	
	 * - bits 6-0 		7 additional bits for value (= 19 bits = 524'288 repetitions/copies/skips)
	 *
	 * byte 4:
	 * - bit 7:			unused
	 * - bits 6-0:		7 additional bits for value (= 26 bits = 67'108'864 repetitions/copies/skips)
	 *
	 * byte 5:			data to repeat (optional, only for repeating)
	 */

	ps = pd = 0;
	while (ps<n)
	{
		count = 0;
		m = m3[ps];
		while ((ps+count<n) && (m3[ps+count]==m)) count++;
		
		d4[pd] = m<<6; 
		pd += encode_value_l2h((uint8_t*)d4+pd, count);
		switch (m)
		{
			case 0: /* verbatim */
					while (count--)
					{
						d4[pd++]=s1[ps++];
					}
					break;
					
			case 1: /* skip */
					ps += count;
					break;
						
			case 2: /* repeat */
					d4[pd++]=s1[ps];
					ps += count;
					break;
		}
	}
	
	return (uint32_t)pd;
}

uint32_t nsrld(char *s1, char *d2, int n, int max)
{
	int ps, pd=0;
	uint8_t m;		// method
	uint32_t v; 	// value
	uint8_t c;
	uint32_t a;
	
	ps=0;
	while (ps<n)
	{
		m = (uint8_t) ((uint8_t)s1[ps] >> 6);
		a = decode_value_l2h((unsigned char*)s1+ps, &v);
		ps += a;	
		
		if (max)
		{
			if (pd+v>max)
			{
				v=max-pd;
				printf("Overflow while decoding - break.\n");
				//break;		
			}
		}
		
		switch (m)
		{
			case 0: /* verbatim */
					while (v--)
					{
						d2[pd++]=s1[ps++];
					}
					break;
					
			case 1: /* skip */
					pd += v;
					break;
						
			case 2: /* repeat */
					c = s1[ps++];
				
					while (v--)
					{
						d2[pd++]=c;
					}
					break;
		}
	
		if (pd>=max) break;		
	}
	
	return (uint32_t)pd;
}

/* does a compressed frame change anything (see nrle.h)? Stops at the first change. */
uint32_t nrle_changed(const char *s1, int n, uint32_t max)
{
	int ps = 0;
	uint32_t pd = 0;
	uint32_t v;
	uint8_t m;

	while ((ps < n) && (pd < max))
	{
		m = (uint8_t)((uint8_t)s1[ps] >> 6);
		ps += decode_value_l2h((unsigned char *)s1 + ps, &v);
		if ((m != 1) && v) return 1;
		pd += v;
	}
	return 0;
}

/* changed range of a compressed frame (see nrle.h): walks the run headers only */
uint32_t nrle_dirty(const char *s1, int n, uint32_t max, uint32_t plane, uint32_t *lo, uint32_t *hi)
{
	int ps = 0;
	uint32_t pd = 0;
	uint32_t v, a, b;
	uint8_t m;

	*lo = plane;
	*hi = 0;

	while ((ps < n) && (pd < max))
	{
		m = (uint8_t)((uint8_t)s1[ps] >> 6);
		ps += decode_value_l2h((unsigned char *)s1 + ps, &v);
		if (pd + v > max) v = max - pd;

		if (m != 1)
		{
			/* verbatim (0) or repeat (2): bytes [pd, pd + v) change */
			a = pd % plane;
			b = a + v;
			if (b > plane) { a = 0; b = plane; }		/* crosses the end of a plane */
			if (a < *lo) *lo = a;
			if (b > *hi) *hi = b;
			ps += (m == 0) ? v : 1;
		}
		pd += v;
	}

	if (*hi <= *lo)
	{
		*lo = *hi = 0;
		return 0;
	}
	return 1;
}
