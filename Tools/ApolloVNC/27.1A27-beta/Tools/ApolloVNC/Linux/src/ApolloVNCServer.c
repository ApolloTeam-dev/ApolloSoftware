/*
 *  ApolloVNCServer (avs) - (c) 2025-2026 RedBug
 *   
 *  A fast framebuffer compression / transmission tool for ApolloVNCClient (avc)
 *   
 *  Compiling: 	See buildall script.
 *
 *  Version: 	See ../common/version.h (must be the same as ApolloVNCClient).
 *
 *  IMPORTANT:	This code only works on little-endian machines (e.g. x86).
 *
 *  The code has now ifdefs for compiling it for either Linux or AmigaOS
 *  Only the Linux version will be public and licensed under GPL.
 *  The exported sources do not contain yt-dld (must be taken from LE or FE)
 *  The AmigaOS version / codepath remains proprietary.
 *
 *  LICENSE
 *
 *  This is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; version 2 of the License, or (at
 *  your option) any later version.
 *
 *  This software is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 */

/* Attempts to use SIMD instructions on x86-64
 * resulted in less performance
 * => abandoned for the moment
 */

//#define USE_X86_SIMD
//#define LINUX
//#define AMIGAOS			// compile the server for AmigaOS
//#define HEARTBEAT			// doesn't work : recv failed: Resource temporarily unavailable => due to mix of blocking / non-blocking send / recv

/* common includes */
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdint.h>
#include <sys/time.h>


// common
#include "nrle.h"					// replaces older xrle
#include "version.h"
#include "avnc_proto_version.h"
#include "discovery.h"				/* answers the "Scan" of ApolloVNCConnect */
#include "lowres.h"					/* lower resolution while an Amiga is connected */
#include "avnc_discovery.h"			/* AVNC_MEDIA_DIR */
#include <sys/stat.h>				/* mkdir() */
#include "clip.h"
#include "video.h"
#include "scale.h"					// SCALE_SMOOTH / SCALE_RAW (the scaler itself is Linux only)

/* separate includes */
#include <assert.h>
#include <signal.h>
#include <malloc.h>
#include <sys/socket.h>
#include <arpa/inet.h>	            // inet_addr
#include <unistd.h>
#include <X11/Xlib.h>               // -lX11
#include <X11/Xutil.h>
#include <X11/Xmd.h> 
#include <X11/Xatom.h>
#include <X11/extensions/Xfixes.h>
#include <fcntl.h>					// fcntl(FD_CLOEXEC)
#include <unistd.h>					// close()
#include <time.h>
#include <netinet/tcp.h>

#include <sys/ipc.h>
#include <sys/shm.h>
#include <X11/extensions/XShm.h>   /* obviously */
#include <sys/wait.h>				// waitpid()
#include "geturl.h"					// "Get" button of the client
#include <ctype.h>


/*
#ifdef USE_X86_SIMD
#include "avs_asm.h"
#endif
*/

#define TCP_NODELAY 1

/* color modes */
/* RGB */
#define VNC_RGB8		81
#define VNC_RGB9		80
#define VNC_RGB12		79
#define VNC_RGB16		78		// legacy color encoding (r5g6b5)
/* YUV */
/* 70-72 and 74-77 were used by removed modes (see archives/color_modes): keep them free */
#define VNC_YUV3N		73		// 3 bits luma, 2 bits chroma, corrected by the client
#define VNC_YUV3N_OLD	70		// 70-72: YUV3N_LUT / _YUVC / _YC of older clients (same data)
#define VNC_YUV4N		69		// N = yuv4 native (reserved by ApolloVNCClient)
#define VNC_YUV8		68
#define VNC_YUV7		67		// only older clients
#define VNC_YUV6		66
#define VNC_YUV5		65
#define VNC_YUV4		64		// YUV4 blitted into YUV8

/* info flags */
#define RIVA_VIDEO_READY 1<<0 	// use this for audio also
#define AVNC_RES_CHANGED (1<<15)	// last message of a session: the resolution changed
#define AVNC_CAPS_LIVE (1<<14)		// every message after COMMAND_CAPS: the live commands work
									// => the client reconnects (sent with htonl(), unlike
									//    the video flag, which the client sees as 0x01000000)

/* timing */
#define MAX_CLOCKS 100


/* global variables */
uint16_t rfb_port = 5555;		// remote framebuffer (rfb) transmission (avs <-> avc)
int OPTION_discovery = 1;		// answer the "Scan" of ApolloVNCConnect (nodiscovery: off)
char *OPTION_lowres = NULL;		// lowres=ask|no|yes|WxH (NULL = ask, see lowres.c)
uint16_t vnc_port = 5900;		// keyboard / mousevents (vnc) transmission (x11vnc <-> zvnc4avnc)
uint8_t vnc_mask = 0xff;		// 0xff = 8 bits color depth default (VNC_YUV8)
uint16_t vnc_mask16 = 0xffff;

char authentification = 1;		// password (pw) by default, nopw: without
uint32_t auth_ip_high = 0;
uint32_t auth_ip_min = 0;
uint32_t auth_ip_max = 0;
char* auth_ip_str = NULL;

uint16_t scrwidth, scrheight;
uint32_t scrsize, msgsize;
/* PIP on Apollo V4: the line length of the PIP buffer must be a multiple of
 * 16 pixels => other widths (e.g. 1366) are sent padded to the next multiple
 * (1376), the extra pixels on the right are black. scrwidth is the padded
 * width of the frames sent, vis_width the real (or scaled) width of the
 * screen. The client shows only vis_width pixels. */
#define PAD_WIDTH(w)	(((w) + 15) & ~15)
uint16_t vis_width;
uint8_t pad_on;						// scrwidth != vis_width => copy each line into padbuf
uint8_t *padbuf;					// PAD_WIDTH(screen width) * height * 4 bytes
uint8_t res_changed;				// session ended because the resolution changed (or COMMAND_RECONNECT)
uint8_t client_caps;				// the client sent COMMAND_CAPS (Linux server only)
uint16_t clipcheck_session;			// clipboard frequency the client asked for (COMMAND_CLIP_L2V_ON)
uint32_t transformed_size, transbuf_size[2],compressed_size, disposable_size, test_size, test_count;
uint32_t compressed_size_high, compressed_size_low;
int chunksize = 16*1280;
   
char *client_message, *actdata, *compressed, *decompressed, *disposable, *uvbuf, *transformed_buffer, *transbuf[2], *clipbuffer, *test_buffer, *markers;

uint8_t transindex;
 
#define AVS_PATHLEN 512			// home / install directory
#define AVS_FILELEN (AVS_PATHLEN+64)	// a file in one of them

char shell_cmd[AVS_FILELEN+128];	// x11vnc / pkill command line
char home_directory[AVS_PATHLEN];
char pwd_path[AVS_PATHLEN];		// path to present working directory (pwd)
char video_target_file[AVS_FILELEN];    // ~/Downloads/ApolloVNC/avnctmpdld.mpg (but with full pathname)
char audio_target_file[AVS_FILELEN];    // ~/Downloads/ApolloVNC/avnctmpdld.mp3 (but with full pathname)
char urls_list_file[AVS_FILELEN]; 		// ~/ApolloVNCServer/urls.txt

uint16_t OPTION_verbose = 0;	// 0-9 levels for less / more output */
uint16_t OPTION_clipcheck = 24; 	// every 24th loop
uint8_t OPTION_videoplayback = 0;
uint8_t OPTION_downloadquality=1; 	// resolution/format: 0=low (640x360), 1=medium (720x405), 2=high (848x480), 3=audio (mp3)
uint16_t OPTION_scalewidth;	
uint16_t OPTION_scaleheight;
uint8_t OPTION_scalemode=SCALE_SMOOTH;	// SCALEMODE of the client (byte 242 of the 1st message)
struct Scaler scaler;				// tables of the current connection (see scale.c)
uint8_t OPTION_runstartupscript=0;
uint16_t OPTION_timing=0;
char OPTION_repeatstr[20] = { "-norepeat " };
uint16_t OPTION_serverstop=0;
char OPTION_remotepointer=0;
uint16_t OPTION_videobitrateavg=2500;
uint16_t OPTION_videobitratemax=3000;
uint8_t OPTION_xshm=1;			// MIT shared memory extension for X11 (default: use it if available, NOXSHM: XGetImage())

time_t avnc_time; // = time(NULL);
struct tm avnc_tm; // = *localtime(&t);
char timestr[20];
uint32_t timelong=0;
  
/*
float yuv1[4],yuv2[4];
float rgb1[4],rgb2[4];
*/
/*
// SIMD YUV2RGB
float mr[4] = {0.257,-0.148,0.439,0}; 	// multiply red
float mg[4] = {0.504,-0.291,-0.368,0}; 	// multiply green
float mb[4] = {0.098,0.439,-0.071,0};	// multiply blue
float fa[4] = {16,128,128,0};			// final add
*/
    
/* conversion function ptr */
uint32_t (*TransformGeneric)(unsigned char*, unsigned long, unsigned char*, unsigned char*);

/* conversion functions 
 * (portable C) 
 */

/* rgb -> yuv formula */

void RGB2YUV(double *Y, double *U, double *V, const double R, const double G, const double B)
{
  *Y =  0.257 * R + 0.504 * G + 0.098 * B +  16;
  *U = -0.148 * R - 0.291 * G + 0.439 * B + 128;
  *V =  0.439 * R - 0.368 * G - 0.071 * B + 128;
}

/* YUV3N: the levels the client can show (nibbles of the native YUV4 mode)
 * => those of Blit8GrayPlusColorToYUYV4_YUVC in the client: change both together */
static const uint8_t yuv3_luma_levels[8] = { 0, 2, 4, 6, 9, 11, 13, 15 };
static const uint8_t yuv3_chroma_levels[4] = { 0, 5, 8, 13 };
#define YUV3_GRAY	16		/* less chroma than this (distance from 128) is shown as gray */

uint8_t yuv3_luma[256];			/* y => nearest luma code */
uint8_t yuv3_chroma[64][64];	/* [u>>2][v>>2] => chroma codes %uuvv */

/* Luma: nearest level. The low bits can't simply be cut off, this makes the
 * picture darker. */
static uint8_t NearestLuma(int y)
{
	int i, best=0, bestdist=256;
	for (i=0; i<8; i++)
	{
		int level = yuv3_luma_levels[i] << 4, dist;
		if (level < 16) level = 16;			/* black */
		if (level > 235) level = 235;		/* white */
		dist = abs(level - y);
		if (dist < bestdist) { best = i; bestdist = dist; }
	}
	return best;
}

/* Chroma: u and v are selected together. The nearest level of each one alone
 * would turn all weaker colors into gray (the first level beside gray is far
 * away), cutting off the low bits would give grays a green or yellow tint.
 * => nearly neutral colors are gray, all others get the closest hue first
 *    and then the closest saturation */
static uint8_t NearestChroma(double u, double v)
{
	int i, best=0;
	double bestcost=1e30, sat=sqrt(u*u + v*v);

	for (i=0; i<16; i++)
	{
		double lu = (yuv3_chroma_levels[i>>2] << 4) - 128;
		double lv = (yuv3_chroma_levels[i&3] << 4) - 128;
		double lsat = sqrt(lu*lu + lv*lv), cost;

		if (sat < YUV3_GRAY)
		{
			if (lsat == 0) return i;
			continue;
		}
		if (lsat == 0) continue;
		cost = (1.0 - (u*lu + v*lv) / (sat*lsat)) * 20000.0 + (lsat-sat) * (lsat-sat);
		if (cost < bestcost) { best = i; bestcost = cost; }
	}
	return best;
}

void InitYUV3Tables(void)
{
	int u, v;
	for (u=0; u<256; u++) yuv3_luma[u] = NearestLuma(u);
	for (u=0; u<64; u++)
		for (v=0; v<64; v++)
			yuv3_chroma[u][v] = NearestChroma(u*4 + 1.5 - 128, v*4 + 1.5 - 128);	/* middle of the 4 values */
}

/* YUV4 / YUV4N: 8 bit => code of the nearest of the 16 levels the client
 * shows (cutting off the low bits makes the picture darker and gives nearly
 * neutral colors a tint). The client shows a code n as
 * - YUV4 (on a YUV8 screen): n << 4 = 0, 16, ... 240
 * - YUV4N (native YUV4 mode): n * 17 = 0, 17, ... 255 (the hardware doubles the nibble)
 * The client tells which one in byte 243 of the first message (FM243_YUV4_NATIVE),
 * older clients send 0 = YUV4.
 * Chroma always uses n << 4: 8 = 128 is the only neutral level (with n * 17 there
 * would be none, and nearly neutral grays would get a green or yellow tint). */
#define FM243_YUV4_NATIVE	1
/* luma code = ((value + 8) * yuv4_mul) >> 16, at most 15
 * => YUV4: mul 4096 = (value + 8) / 16, YUV4N: mul 3856 = (value + 8) / 17
 * chroma code = (value + 8) >> 4, at most 15
 * Luma: levels above 235 look white (235), so the top level is already the
 * nearest a bit lower: luma >= yuv4_white gets + yuv4_whiteadd.
 * (no table: the compiler can vectorize it, a table lookup is much slower) */
uint32_t yuv4_mul = 4096, yuv4_white = 230, yuv4_whiteadd = 2;

void InitYUV4Tables(int native)
{
	yuv4_mul = native ? 3856 : 4096;
	yuv4_white = native ? 229 : 230;
	yuv4_whiteadd = native ? 1 : 2;
}

/* rgb32 -> yuv functions */

uint32_t RGB2YUV3(unsigned char* data, unsigned long n, unsigned char* d, unsigned char* uv)
{
	/* RGB32 -> YUV3 
	 * => speedy, but with a slightly better luma quality 
	 * 
	 * This mode uses 3bits for luma (y).
	 * It then packs 2x y (= 6bits) + 1x chroma into 1 byte.
	 * Four y share the same chroma (so that two lines have to be encoded at once).
	 * Bytes: (1) yyu (line1 =: d) (2) yyv (line2 =: uv)
	 *
	 * In order to NOT modify the function parameters (because it is normally called
	 * via a function ptr) use scrwidth global variable.
	 */
    
    long i;
	unsigned char* s1 = data;
    unsigned char* s2 = data + (scrwidth << 2);
    
	float rn1, gn1, bn1, rn2, gn2, bn2, rn3, gn3, bn3, rn4, gn4, bn4;
    float y1, u1, v1, y2, u2, v2, y3, u3, v3, y4, u4, v4;

    unsigned char *ouv=uv;
    unsigned char mu, mv, chroma;
    
    uint32_t loopcount=0;
    
    for (i=0; i<(n>>2); i++)
    {
        
		rn1 = (float)s1[2]; 
        gn1 = (float)s1[1]; 
        bn1 = (float)s1[0]; 
        
        rn2 = (float)s1[6]; 
        gn2 = (float)s1[5]; 
        bn2 = (float)s1[4]; 
        
        rn3 = (float)s2[2]; 
        gn3 = (float)s2[1]; 
        bn3 = (float)s2[0]; 
        
        rn4 = (float)s2[6]; 
        gn4 = (float)s2[5]; 
        bn4 = (float)s2[4]; 
        
        // manual inline (for speed)
		// RGB2YUV(&y1,&u1,&v1,rn1,gn1,bn1);
      	// RGB2YUV(&y2,&u2,&v2,rn2,gn2,bn2);
      	y1 =  0.257 * rn1 + 0.504 * gn1 + 0.098 * bn1 +  16;
  		u1 = -0.148 * rn1 - 0.291 * gn1 + 0.439 * bn1 + 128;
  		v1 =  0.439 * rn1 - 0.368 * gn1 - 0.071 * bn1 + 128;
  
  		y2 =  0.257 * rn2 + 0.504 * gn2 + 0.098 * bn2 +  16;
  		u2 = -0.148 * rn2 - 0.291 * gn2 + 0.439 * bn2 + 128;
  		v2 =  0.439 * rn2 - 0.368 * gn2 - 0.071 * bn2 + 128;
  
  		y3 =  0.257 * rn3 + 0.504 * gn3 + 0.098 * bn3 +  16;
  		u3 = -0.148 * rn3 - 0.291 * gn3 + 0.439 * bn3 + 128;
  		v3 =  0.439 * rn3 - 0.368 * gn3 - 0.071 * bn3 + 128;
  
  		y4 =  0.257 * rn4 + 0.504 * gn4 + 0.098 * bn4 +  16;
  		u4 = -0.148 * rn4 - 0.291 * gn4 + 0.439 * bn4 + 128;
  		v4 =  0.439 * rn4 - 0.368 * gn4 - 0.071 * bn4 + 128;
  		
      	mu = 0.25 * (u1 + u2 + u3 + u4);
        mv = 0.25 * (v1 + v2 + v3 + v4);

        chroma = yuv3_chroma[mu>>2][mv>>2];
        *d++  = (yuv3_luma[(unsigned char)y1] << 5) | (yuv3_luma[(unsigned char)y2] << 2) | (chroma >> 2);
        *uv++ = (yuv3_luma[(unsigned char)y3] << 5) | (yuv3_luma[(unsigned char)y4] << 2) | (chroma & 3);
        
        s1 += 8;
        s2 += 8;
        
        loopcount += 1;
        
        if (loopcount == (scrwidth >> 1))
        {
        	loopcount = 0;
        	
        	s1 = s2;
			s2 = s1 + (scrwidth << 2);
        }
    }
    
    /* reorder uvuv */
    
    uv=ouv;
    
    for (i=0; i<(n>>2); i++)
    {
        *d++ = *uv++;
    }
    
    return n>>1;
}

uint32_t RGB2YUV4(unsigned char* data, unsigned long n, unsigned char* d, unsigned char* uv)
{
	/* RGB32 -> YUV4 
	 * => fastest / default mode 
	 * => limited color accuracy 
	 */
    long i;
	unsigned char* s = data;
    
	float rn1, gn1, bn1, rn2, gn2, bn2;
    float y1, u1, v1, y2, u2, v2; 	

    unsigned char *ouv=uv;
    unsigned char mu, mv;
    const uint32_t mul = yuv4_mul, white = yuv4_white, whiteadd = yuv4_whiteadd;	/* local: no reload in the loop */
    
    for (i=0; i<(n>>1); i++)
    {
        
		rn1 = (float)s[2]; 
        gn1 = (float)s[1]; 
        bn1 = (float)s[0]; 
        
        rn2 = (float)s[6]; 
        gn2 = (float)s[5]; 
        bn2 = (float)s[4]; 
         
        // manual inline (for speed)
		// RGB2YUV(&y1,&u1,&v1,rn1,gn1,bn1);
      	// RGB2YUV(&y2,&u2,&v2,rn2,gn2,bn2);
      	y1 =  0.257 * rn1 + 0.504 * gn1 + 0.098 * bn1 +  16;
  		u1 = -0.148 * rn1 - 0.291 * gn1 + 0.439 * bn1 + 128;
  		v1 =  0.439 * rn1 - 0.368 * gn1 - 0.071 * bn1 + 128;
  
  		y2 =  0.257 * rn2 + 0.504 * gn2 + 0.098 * bn2 +  16;
  		u2 = -0.148 * rn2 - 0.291 * gn2 + 0.439 * bn2 + 128;
  		v2 =  0.439 * rn2 - 0.368 * gn2 - 0.071 * bn2 + 128;
  
      	mu = 0.5 * (u1 + u2);
        mv = 0.5 * (v1 + v2);
	        
        {
        	uint32_t l1 = (unsigned char)y1, l2 = (unsigned char)y2;
        	l1 += (l1 >= white) ? whiteadd : 0;
        	l2 += (l2 >= white) ? whiteadd : 0;
        	uint32_t q1 = ((l1 + 8) * mul) >> 16, q2 = ((l2 + 8) * mul) >> 16;
        	uint32_t qu = ((uint32_t)mu + 8) >> 4, qv = ((uint32_t)mv + 8) >> 4;
        	if (q1 > 15) q1 = 15;
        	if (q2 > 15) q2 = 15;
        	if (qu > 15) qu = 15;
        	if (qv > 15) qv = 15;
        	*d++  = (q1 << 4) | q2;
        	*uv++ = (qu << 4) | qv;
        }
        
        s  += 8;
    }
    
    /* reorder uvuv to uuuuuu vvvvvvvv */
    
    uv=ouv;
    
    for (i=0; i<(n>>1); i++)
    {
        *d++ = *uv++;
    }
    
    return n;
}

uint32_t RGB2YUV8(unsigned char* data, unsigned long n, unsigned char* d, unsigned char* uv)
{
	/* RGB32 -> YUV8 
     * => using a mask it is possible to define any color depth
	 * => masks: 0xf0 = 4 bits, 0xf8 = 5 bits, 0xfc = 6 bits, 0xfe = 7 bits, 0xff = 8 bits
     * => best compromise between compression (speed) and quality is probably YUV6 (0xfc)
     */

	long i;
    unsigned char* s=data;
    float rn1, gn1, bn1, rn2, gn2, bn2;
    float y1, u1, v1, y2, u2, v2;
     
    unsigned char *ouv=uv;
    unsigned char mask = vnc_mask; 	// set globally at startup (COLORFMT option)

    for (i=0; i<(n>>1); i++)
    {
    
    	rn1 = (float)s[2]; 
        gn1 = (float)s[1]; 
        bn1 = (float)s[0]; 
        
        rn2 = (float)s[6]; 
        gn2 = (float)s[5]; 
        bn2 = (float)s[4]; 
         
        // manual inline (for speed)
		// RGB2YUV(&y1,&u1,&v1,rn1,gn1,bn1);
      	// RGB2YUV(&y2,&u2,&v2,rn2,gn2,bn2);
      	y1 =  0.257 * rn1 + 0.504 * gn1 + 0.098 * bn1 +  16;
  		u1 = -0.148 * rn1 - 0.291 * gn1 + 0.439 * bn1 + 128;
  		v1 =  0.439 * rn1 - 0.368 * gn1 - 0.071 * bn1 + 128;
  
  		y2 =  0.257 * rn2 + 0.504 * gn2 + 0.098 * bn2 +  16;
  		u2 = -0.148 * rn2 - 0.291 * gn2 + 0.439 * bn2 + 128;
  		v2 =  0.439 * rn2 - 0.368 * gn2 - 0.071 * bn2 + 128;
        
        *d++ = (unsigned char)y1 & mask;
        *d++ = (unsigned char)y2 & mask;
     
        *uv++ = (unsigned char)(0.5 * (u1 + u2)) & mask;  
        *uv++ = (unsigned char)(0.5 * (v1 + v2)) & mask;  
        
        s  += 8;
    }
    
    uv=ouv;
    
    /* reorder uvuv to uuuuuu vvvvvvvv */

    for (i=0; i<(n>>1); i++)
    {
        *d++ = *uv++;
        uv++;
    }
    
    uv=ouv+1;
    
	for (i=0; i<(n>>1); i++)
    {
        *d++ = *uv++;
        uv++;
    }
    
    return n*2;
}

/* rgb32 -> RGB16 / RGB8 functions */

uint32_t RGB2RGB16(unsigned char* data, unsigned long n, unsigned char* d1, unsigned char* d2)
{
	/* RGB32 -> R5G6B5 
	 * => legacy (V2) color encoding
	 */
    long i;
	
	unsigned char* s = data;
    unsigned char r,g,b;
     
    unsigned char* ah = d1;				// high byte = R5G3
    unsigned char* al = d1 + n;			// low byte = G3B5 (n = scrsize = width * height)
    
    for (i=0; i<n; i++)
    {
		r = s[2] & vnc_mask; 
        g = s[1] & vnc_mask; 
        b = s[0] & vnc_mask; 
        *ah    = ((unsigned char)r) & 0xf8;		// %11111000
        *ah++ |= ((unsigned char)g>>5) & 0x07;  // %00000111
        
        *al    = ((unsigned char)g<<3) & 0xe0;	// %11100000
        *al++ |= ((unsigned char)b>>3) & 0x1f;	// %00011111 
        
        s  += 4;
    }
     
    return n<<1;
}


uint32_t TRS_ARGB32_RGB8_C(unsigned char* data, unsigned long n, unsigned char* d1, unsigned char* d2)
{
	/* ARGB32 -> R3G3B2 
	 * => legacy (V2) compact color encoding
	 */
    long i;
	
	unsigned char* s = data;
    unsigned char r,g,b;
	
    for (i=0; i<n; i++)
    {
		r = s[2] & vnc_mask; 
        g = s[1] & vnc_mask; 
        b = s[0] & vnc_mask; 
		if ((r==g) && (r==b)) // && (r!=0xe0))     
    	{
    		// correct gray (ASM function on Amiga does not do that)
    		r &= 0xc0;
    		g &= 0xc0;
    	}
        
        *d1++  = r | ((unsigned char)g>>3) | ((unsigned char)b>>6);
      
        s  += 4;
    }
    
    return n;
}

/* timing functions
 * => only used during development 
 */

struct timeval start[MAX_CLOCKS], end[MAX_CLOCKS];
double tmin[MAX_CLOCKS],tavg[MAX_CLOCKS],tmax[MAX_CLOCKS],tfpsmin[MAX_CLOCKS],tfpsmax[MAX_CLOCKS];
uint64_t tset[MAX_CLOCKS],tfps[MAX_CLOCKS];
char tlabels[2000];
char *actlabelsptr=tlabels;
char *tlabelsptr[2000];
struct timeval globalstart, globalstop;

long micros_used, secs_used;
double milliseconds;

#ifdef HEARTBEAT
/* heartbeat variables */
struct timeval last_heartbeat, actual_heartbeat;
uint32_t heartbeat_limit=10; // no heartbeat after 10 seconds => abort
uint32_t heartbeat_delta;
uint8_t heartbeat_started;


uint8_t heartbeat_ok(void)
{
	gettimeofday(&actual_heartbeat, NULL);
	if (heartbeat_started)
	{
		heartbeat_delta = (actual_heartbeat.tv_sec - last_heartbeat.tv_sec); 
		
		if (heartbeat_delta < heartbeat_limit) return 1;
		else return 0; //return 0;	
   } 
   else return 1;
}
#endif

void startclock(int n)
{
    // NOTE: n might not be > MAX_CLOCKS
    // => do not check for this boundary
    gettimeofday(&start[n], NULL);
    
    // init stats
    if (!tset[n])
    {
    	tmin[n]=tfpsmin[n]=0xffffffff;
    	tmax[n]=tfpsmax[n]=0;
    	tavg[n]=0;
    	tset[n]=1;
    }
}

void stopclock(int n, char *s, int fps)
{
	// NOTE: n might not be > MAX_CLOCKS
    // => do not check for this boundary
	int ignore=5;
	
	// save label
	if (tset[n]==1)
	{
		int l=strlen(s);
		strcpy(actlabelsptr,s);
		actlabelsptr[l]=0;
		tlabelsptr[n]=actlabelsptr;
		actlabelsptr+=l+1;
		tfps[n]=fps;
	}
	
	// get actual time
    gettimeofday(&end[n], NULL);
    secs_used=(end[n].tv_sec - start[n].tv_sec);
    micros_used= ((secs_used*1000000) + end[n].tv_usec) - (start[n].tv_usec);
    milliseconds = (double)micros_used / 1000.0;
    
    if (tset[n]<ignore)
    {
    	// don't do anything!
    }
    else if (tset[n] == ignore)
    {
    	tmin[n]=milliseconds;
    	tmax[n]=milliseconds;
    	tavg[n]=milliseconds;
    }
    else
    {
    	// update statistics
    	
    	// ms
    	if (milliseconds<tmin[n])  tmin[n]=milliseconds;
    	else if (milliseconds>tmax[n]) tmax[n]=milliseconds;
    	
    	//fps
    	if ((tfps[n]) && (tset[n]>1))
    	{
    		double actfps=1000.0/milliseconds;
    		if (actfps<tfpsmin[n]) tfpsmin[n]=actfps;
    		else if (actfps>tfpsmax[n]) tfpsmax[n]=actfps;
        			          
    		tavg[n] = ((tavg[n] * (tset[n]-ignore)) + milliseconds) / (tset[n]-ignore+1);
    	}
    }
    tset[n]+=1;
    
    // print
    if (fps) printf("%s %lf ms [%4.2lf fps]\n", s, milliseconds, 1000.0 / milliseconds);
    else printf("%s %4.2lf ms\n", s, milliseconds);
}

void showclockstats(void)
{
	// show stats (and reset tset => new min / max count will be started)
	int i;
	printf("Timing - stats:\n");
	
	for (i=0; i<MAX_CLOCKS; i++)
	{
		if (tset[i]>=1)
		{
			if (tfps[i])
			{
				printf("%s (ms):  min: %4.2lf ms max: %4.2lf ms avg: %4.2lf ms\n", tlabelsptr[i], tmin[i], tmax[i], tavg[i]);
				printf("%s (fps): min: %4.2lf fps max: %4.2lf fps avg: %4.2lf fps\n", tlabelsptr[i], tfpsmin[i], tfpsmax[i], 1000.0/tavg[i]);
			}
			else printf("%s (ms):  min: %4.2lf ms max: %4.2lf ms avg: %4.2lf ms\n", tlabelsptr[i], tmin[i], tmax[i], tavg[i]);
		}
		tset[i]=0; // reset
	}
}

/* data structures
 * => for tcp communication 
 */

struct ConnectionHeader
{
    uint16_t rx,ry;         // resolution width, height
    uint16_t ox,oy;			// original width, height
	/* not really needed
     * (but keep them atm)
     */    
	uint16_t mx,my;         // initial mouse position 
	uint32_t timestamp;		// connection timestamp
};

struct MessageHeader
{
    uint32_t size;			// size included twice (for check on Vampire side)
	uint32_t size_chk;		// => keep that as long we are not 100% sure that send_size bug is gone
	uint32_t clip_size;		// if there is a clipboard (otherwise 0)	
	/* not really needed
     * (but keep them atm)
     */      
	uint16_t mx, my;        // mouse x, y
	uint32_t info_flags;    
	uint16_t decoding_hint; // e.g. low or high (originally used to split a frame in two transmissions)
};

/* send commands
 * => sent from ApolloVNCClient
 * => a command atm is 1 byte with one of these values (KISS)
 */
#define COMMAND_GET 1
#define COMMAND_NEXT 2
#define COMMAND_NEWCLIP 3
#define COMMAND_MOVE_VIDEO 4
#define COMMAND_DLD_QUALITY 5
#define COMMAND_FETCH_URL 6		// Get: copy the url of the browser and download its video
#define COMMAND_FETCH_URL_FS 7	// same, from the fullscreen corner (its click also reached Linux)
/* menu of the client: one byte each (no payload), so an older server ignores them */
#define COMMAND_CAPS 8			// mark the headers with AVNC_CAPS_LIVE: the client may use 9-15
#define COMMAND_RECONNECT 9		// end the session and restart (even with SERVERSTOP)
#define COMMAND_SCALE_SMOOTH 10	// SCALEMODE during the session
#define COMMAND_SCALE_RAW 11
#define COMMAND_PTR_ON 12		// REMOTEPOINTER during the session
#define COMMAND_PTR_OFF 13
#define COMMAND_CLIP_L2V_ON 14	// clipboard Linux => Amiga during the session
#define COMMAND_CLIP_L2V_OFF 15
#define COMMAND_QUIT 255

/* X11 related functions / data structures
 * => probably not needed (but keep them atm)
 */
static int _XlibErrorHandler(Display *display, XErrorEvent *event) {
    fprintf(stderr, "An error occured detecting the mouse position\n");
    return True;
}

/* resolution changed (e.g. with the display settings, xrandr)?
 * => compares the size of the root window with w x h (one round trip, ~25 us) */
int RootSizeChanged(Display *d, int w, int h)
{
	Window r;
	int x, y;
	unsigned int gw, gh, bw, depth;
	if (!XGetGeometry(d, DefaultRootWindow(d), &r, &x, &y, &gw, &gh, &bw, &depth)) return 0;
	return ((int)gw != w) || ((int)gh != h);
}

/* X11 mouse pointer position */

struct MPP {
    uint16_t x;
    uint16_t y;
};

struct MPP mympp;

struct MPP* ReadMousePointerPosition(Display* display) {
    int number_of_screens;
    int i;
    Bool result = False;
    Window *root_windows;
    Window window_returned;
    int root_x, root_y;
    int win_x, win_y;
    unsigned int mask_return;

// apparently ReadMousePointerPosition() works with xshm enable now!?    
//if (!OPTION_xshm)
//{
    XSetErrorHandler(_XlibErrorHandler);
    number_of_screens = XScreenCount(display);
    //fprintf(stderr, "There are %d screens available in this X session\n", number_of_screens);
    root_windows = malloc(sizeof(Window) * number_of_screens);
    for (i = 0; i < number_of_screens; i++) {
        root_windows[i] = XRootWindow(display, i);
    }
    for (i = 0; i < number_of_screens; i++) {
        result = XQueryPointer(display, root_windows[i], &window_returned,
                &window_returned, &root_x, &root_y, &win_x, &win_y,
                &mask_return);
        if (result == True) {
            break;
        }
    }
    if (result != True) {
        fprintf(stderr, "No mouse found.\n");
        return NULL;
    }
    //printf("mouse (%d,%d)\n", root_x, root_y);
    mympp.x = root_x;
    mympp.y = root_y;
    
    free(root_windows);
    return (struct MPP*) &mympp;
/*}
else
{
	printf("mouse position not read.\n");
	mympp.x = 0;
	mympp.y = 0;
	return (struct MPP*) &mympp;
} 
*/   
}

/* Shell args
 * => can be give in the format: OPTION=x
 * => x <=> value or string
 */

char* GetStringArg(char *s)
{
	/* Searches for '=' after OPTION
     * => returns p to 1st char after '='
     */
    char *p = strchr(s, '=');
    if (p) return p+1;
    else return p;
}

/* Separate functions
 * (taken out of main for better readybility)
 */

void PrintVersion(void)
{
	/* Print version 
     * => same as ApolloVNCClient (version.h is copied over)
     * => avs and avc must be in sync (same version)
     */
	fputs("ApolloVNCServer " APOLLOVNC_VERSION " " APOLLOVNC_COPYRIGHT, stdout);	// not printf(): the string contains \0
	printf("\n");
}

/* value of OPTION=value: stops the server with a message if it is missing
 * (GetStringArg() returns NULL then, which crashed atoi() / strchr())
 */
char* RequireArg(char *s)
{
	char *v = GetStringArg(s);
	if (!v || !*v)
	{
		printf("Option %s needs a value (e.g. %s=...) - aborting.\n", s, s);
		exit(1);
	}
	return v;
}

/* port number for OPTION=port: 1-65535 */
uint16_t RequirePort(char *s)
{
	char *v = RequireArg(s), *e;
	long port = strtol(v, &e, 10);
	if (*e || port < 1 || port > 65535)
	{
		printf("Option %s: invalid port number (1-65535) - aborting.\n", s);
		exit(1);
	}
	return (uint16_t)port;
}

void ReadShellArgs(int argc, char* argv[])
{
	int i;
	for (i=1; i<argc; i++)
    {
        if (!(strcmp(argv[i],"pw")) || (!(strcmp(argv[i],"PW")))) 
            authentification = 1; // the default
        if (!strcmp(argv[i], "nopw") || !strcmp(argv[i], "NOPW"))
            authentification = 0;
        if (!(strncmp(argv[i],"ip", 2)) || (!strncmp(argv[i], "IP", 2)))
        {
            char *a = RequireArg(argv[i]);
            char *p = strchr(a,'-');
            if (p) p[0] = '\0';
            auth_ip_high = inet_addr(a);
            if (auth_ip_high == INADDR_NONE)
            {
                printf("Option %s: invalid IP address (ip=a.b.c.d or a range ip=a.b.c.d-e) - aborting.\n", argv[i]);
                exit(1);
            }
            if (p) 
            { 
                auth_ip_min = auth_ip_high >> 24 & 0xff;
                auth_ip_max = atoi(p+1);
                if (auth_ip_max < auth_ip_min || auth_ip_max > 255)
                {
                    printf("Option ip: invalid range %u-%u (last number of the address) - aborting.\n", auth_ip_min, auth_ip_max);
                    exit(1);
                }
            }
            if (OPTION_verbose>=9) printf("option: ip = %s [%x] min: %u max: %u\n", 
                a, auth_ip_high, auth_ip_min, auth_ip_max);
            //auth_ip_str = p;
        }
		if (!(strncmp(argv[i],"rfbport", 7)) || (!strncmp(argv[i], "RFBPORT", 7)))
        {
			rfb_port = RequirePort(argv[i]);
			if (OPTION_verbose>=1) printf("option rfb_port=%u\n", rfb_port);		
		}
		if (!(strncmp(argv[i],"vncport", 7)) || (!strncmp(argv[i], "VNCPORT", 7)))
        {
			vnc_port = RequirePort(argv[i]);
			if (OPTION_verbose>=1) printf("option vnc_port=%u\n", vnc_port);	
		}
		if (!strncmp(argv[i], "lowres", 6) || !strncmp(argv[i], "LOWRES", 6))
			OPTION_lowres = RequireArg(argv[i]);
		if (!strcmp(argv[i], "nodiscovery") || !strcmp(argv[i], "NODISCOVERY"))
			OPTION_discovery = 0;
		if (!(strncmp(argv[i],"verbose", 7)) || (!strncmp(argv[i], "VERBOSE", 7)))
        {
			OPTION_verbose = atoi(RequireArg(argv[i]));	
		}
            
        if (!(strncmp(argv[i],"startup", 7)) || (!strncmp(argv[i], "STARTUP", 7)))
        {
			OPTION_runstartupscript=1;
			if (OPTION_verbose>=1) printf("startup=%u\n", OPTION_runstartupscript);
		}
		if (!(strncmp(argv[i],"timing", 6)) || (!strncmp(argv[i], "TIMING", 6)))
        {
			OPTION_timing=atoi(RequireArg(argv[i]));
			if (OPTION_verbose>=1) printf("timing=%u\n", OPTION_timing);
		}
		if (!(strncmp(argv[i],"repeat", 6)) || (!strncmp(argv[i], "REPEAT", 6)))
        {
			strcpy(OPTION_repeatstr, "-repeat ");
		}
		else if (!(strncmp(argv[i],"norepeat", 8)) || (!strncmp(argv[i], "NOREPEAT", 8)))
        {
			strcpy(OPTION_repeatstr, "-norepeat ");
		} 
		if (!(strncmp(argv[i],"xshm", 4)) || (!strncmp(argv[i], "XSHM", 4)))
        {
        	if (OPTION_verbose>=1) printf("Use XShm (if available).\n");
			OPTION_xshm=1; // try XShmGetImage() (fall back to XGetImage() if not available) - this is the default
		}
		else if (!(strncmp(argv[i],"noxshm", 6)) || (!strncmp(argv[i], "NOXSHM", 6)))
        {
        	if (OPTION_verbose>=1) printf("Don't use XShm.\n");
			OPTION_xshm=0; // always use XGetImage()
		}
    }
}

/* the password is the default: tell it if there is none (x11vnc doesn't start
 * then). Never fall back to a server without a password. */
void CheckPasswordFile(void)
{
	char path[AVS_FILELEN];

	if (!authentification)
	{
		printf("WARNING: running WITHOUT a password (option nopw): everybody in the network can control this PC.\n");
		return;
	}
	snprintf(path, sizeof(path), "%s/.vnc/passwd", home_directory);
	if (access(path, R_OK) != 0)
		printf("WARNING: there is no password (%s): keyboard and mouse will NOT work.\n"
		       "Run install-avnc (or x11vnc -storepasswd) to set it, or use the option nopw to run without a password.\n", path);
}

void StartX11VNC(void)
{
	/* start x11vnc 
	 * => with or without authentification 
	 */	
	if (authentification) 
    {
        /* run in the background, its output goes to the avs terminal
         * (x11vnc -quiet only prints the desktop / port and errors, e.g. about the password file) */
        snprintf(shell_cmd, sizeof(shell_cmd), "x11vnc -rfbport %u -nofb -once -quiet %s-rfbauth ~/.vnc/passwd &", vnc_port, OPTION_repeatstr);
		if (OPTION_verbose>=1) printf("Using PASSWORD in ~/.vnc/passwd\n");
    }
    else snprintf(shell_cmd, sizeof(shell_cmd), "x11vnc -rfbport %u -nofb -once -quiet %s&", vnc_port, OPTION_repeatstr);
	
	system(shell_cmd);

	if (OPTION_verbose>=2) printf("shell_cmd: %s\n", shell_cmd);
}


void StopX11VNC(void)
{
	/* kill x11vnc
	 * => only the one started by this server (its port), not those of other servers
	 */
	sleep(1); // needed for ApolloOS
	snprintf(shell_cmd, sizeof(shell_cmd), "pkill -f '^x11vnc -rfbport %u '", vnc_port);
    system(shell_cmd);
    if (OPTION_verbose>=1) printf("Process x11vnc terminated.\n");
	sleep(1);
}

void AllocBuffers(Screen *scr)
{
	/* big enough for the padded width (see PAD_WIDTH) */
 	scrsize = PAD_WIDTH(scr->width)*scr->height;
    chunksize = 16*PAD_WIDTH(scr->width);
    msgsize = scrsize*4+32; // + MAX_CLIPSIZE;
    if (OPTION_verbose>=1) printf("Screen: %ux%u size: %u\n", scr->width, scr->height, scrsize);
      
    compressed = malloc(scrsize*2 *2 + MAX_CLIPSIZE); // double the size for 4Plus4 + clipboard
    decompressed = malloc(scrsize*2);
    disposable = malloc(scrsize*2);
    markers = malloc(scrsize*2);
    transformed_buffer = malloc(scrsize*2*2);
    transbuf[0] = malloc(scrsize*2*2);
	transbuf[1] = malloc(scrsize*2*2);
    client_message = malloc(msgsize*2);
    uvbuf = malloc(scrsize*2); // full size for yuv8
	clipbuffer=malloc(MAX_CLIPSIZE);
	test_buffer=malloc(scrsize*4);
	padbuf=calloc(scrsize, 4);
}

void FreeBuffers(void)
{
	/* free buffers */
    if (client_message) free(client_message);
    if (compressed) free(compressed);
    if (decompressed) free(decompressed);
    if (disposable) free(disposable);
    if (markers) free(markers);
    if (transformed_buffer) free(transformed_buffer);
    if (transbuf[0]) free(transbuf[0]);
	if (transbuf[1]) free(transbuf[1]);
    if (uvbuf) free(uvbuf);
	if (clipbuffer) free(clipbuffer);
	if (test_buffer) free(test_buffer);
	if (padbuf) free(padbuf);
	padbuf = NULL;
	ScalerFree(&scaler);
}

char CheckClientIP(uint32_t client_ip)
{
	uint32_t client_ip_last = client_ip >> 24 & 0xff;

	if (
	    (auth_ip_high == 0) /* no ip check - any client can connect */
	    ||
	    (client_ip == auth_ip_high)
	    ||
	    ((auth_ip_min != auth_ip_max) && (client_ip_last >= auth_ip_min) && (client_ip_last <= auth_ip_max))
	   ) 
	{
	    if (OPTION_verbose>=1) printf("Connection accepted - IP: %u.%u.%u.%u - Restricted: [0x%02x][0x%08x]\n", 
	        client_ip & 0xff,
	        client_ip >> 8 & 0xff,
	        client_ip >> 16 & 0xff,
	        client_ip >> 24 & 0xff,
	        auth_ip_max, auth_ip_high
	    );
		return 0; // connection accepted
	}
	else 
	{
	    printf("Connection rejected - IP: %u.%u.%u.%u - - Restricted: [0x%02x][0x%08x]\n", 
	        client_ip & 0xff,
	        client_ip >> 8 & 0xff,
	        client_ip >> 16 & 0xff,
	        client_ip >> 24 & 0xff,
	        auth_ip_max, auth_ip_high
	    );
	    return 1; // connection rejected
	}
}

void SetGenericFunctionToTransmissionFormat(uint8_t transmission_format)
{
	switch (transmission_format)
	{
		case VNC_YUV8 :
		case VNC_YUV7 :
		case VNC_YUV6 :
		case VNC_YUV5 :	    
		case 0x6 : 
				TransformGeneric = RGB2YUV8; 
				switch (transmission_format)
				{
					case 0x6 : 
					case VNC_YUV8 : vnc_mask = 0xff; break;
					case VNC_YUV7 : vnc_mask = 0xfe; break;
					case VNC_YUV6 : vnc_mask = 0xfc; break;
					case VNC_YUV5 :	vnc_mask = 0xf8; break;
				}
			break;
		case VNC_YUV4 :
	    		TransformGeneric = RGB2YUV4; break; /* new YUV4 SAGA mode (cores >11400) */
	    case VNC_YUV3N :
	    case VNC_YUV3N_OLD :
	    case VNC_YUV3N_OLD + 1 :
	    case VNC_YUV3N_OLD + 2 :
	    		TransformGeneric = RGB2YUV3; break;
	    case VNC_RGB16 :
	    case VNC_RGB12 :
	    case VNC_RGB9 :
				TransformGeneric = RGB2RGB16; 
	    		switch (transmission_format)
				{
					case VNC_RGB16 : vnc_mask = 0xff; vnc_mask16=0xffff; break; // %11111111
					case VNC_RGB12 : vnc_mask = 0xf0; vnc_mask16=0xf79e; break; // %11110000
					case VNC_RGB9 : vnc_mask = 0xe0; vnc_mask16=0xe71c; break;	// %11100000
					default :
						vnc_mask=0xff; 
				}
	    	break; /* legacy (= non YUV) color encoding */
	    case VNC_RGB8 :
	    		TransformGeneric = TRS_ARGB32_RGB8_C;
				vnc_mask = 0xe0;  //%11100000
		
			break;
		default:
            printf("Color format %u is not supported (YUV2N was removed: use YUV3N).\n", transmission_format);
            TransformGeneric = NULL;
    }
}

int FileExists(char *fname)
{
 	FILE *file;
	if ((file = fopen(fname, "r")))
    {
        fclose(file);
        return 1;
    }
    return 0;
}

/* TCP is a stream: recv() / send() may transfer fewer bytes than asked for
 * => loop until all len bytes are transferred
 * => return len on success, otherwise the number of bytes transferred
 *    before the connection was closed (or -1 on error)
 *    i.e. "!= len" always means: connection lost, stream out of sync
 */
long recv_all(int s, void *buf, long len)
{
	char *p = (char*)buf;
	long got = 0, r;
	while (got < len)
	{
		r = recv(s, p + got, len - got, 0);
		if (r < 0) return -1;
		if (r == 0) break;			// closed by the client
		got += r;
	}
	return got;
}

long send_all(int s, const void *buf, long len)
{
	const char *p = (const char*)buf;
	long sent = 0, r;
	while (sent < len)
	{
		r = send(s, (void*)(p + sent), len - sent, 0);
		if (r <= 0) return r < 0 ? -1 : sent;
		sent += r;
	}
	return sent;
}

/* start a program in the background without a shell
 * => argv[0] is the program, the arguments are passed as they are
 *    (no quoting / expansion: data from the network can't become a command)
 * => double fork: the grandchild is adopted by init, so no zombies are left
 */
void SpawnDetached(char *const argv[])
{
	pid_t pid = fork();
	if (pid < 0)
	{
		perror("fork failed");
		return;
	}
	if (pid == 0)
	{
		/* child */
		if (fork() == 0)
		{
			/* grandchild */
			execv(argv[0], argv);
			perror("execv failed");
			_exit(127);
		}
		_exit(0);
	}
	waitpid(pid, NULL, 0);
}

/* PROGRAM=name (ApolloVNCClient): program to start on the server when connecting
 *
 * The client only sends a NAME. Only lines listed in the allowlist file of the
 * server are started (anything else is refused): the client can't run
 * arbitrary commands on the server.
 *
 * Linux:   ~/.config/ApolloVNC/programs  (survives a reinstall of avs)
 * AmigaOS: PROGDIR:ApolloVNCServer.programs
 *
 * One command line per line, empty lines and lines starting with # are ignored.
 * The client's request must match a line exactly (a trailing "&" is ignored).
 */
#define PROGRAMS_FILE_FMT "%s/.config/ApolloVNC/programs"

/* remove leading / trailing white space and a trailing "&" (in place) */
static char* TrimCommand(char *s)
{
	char *e;
	while (*s == ' ' || *s == '\t') s++;
	e = s + strlen(s);
	while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n' || e[-1] == '\r' || e[-1] == '&')) e--;
	*e = 0;
	return s;
}

void RunAllowedProgram(char *request)
{
	char path[AVS_FILELEN];
	char line[256];
	char *req, *l;
	FILE *fh;
	int found = 0;

	req = TrimCommand(request);
	if (!*req) return;

	snprintf(path, sizeof(path), PROGRAMS_FILE_FMT, home_directory);

	if ((fh = fopen(path, "r")))
	{
		while (!found && fgets(line, sizeof(line), fh))
		{
			l = TrimCommand(line);
			if (*l == 0 || *l == '#') continue;
			if (!strcmp(l, req)) found = 1;
		}
		fclose(fh);
	}

	if (!found)
	{
		/* don't echo control characters from the network to the terminal */
		for (l = req; *l; l++) if ((unsigned char)*l < ' ' || *l == 0x7f) *l = '?';
		printf("PROGRAM refused: \"%s\" is not listed in %s\n", req, path);
		return;
	}

	if (OPTION_verbose>=1) printf("Starting program: %s\n", line);
	{
		/* the line was written by the owner of the server: run it with the shell
		 * (so that it can use quotes, redirections, environment variables ...) */
		char *argv[] = { "/bin/sh", "-c", l, NULL };
		SpawnDetached(argv);
	}
}

/* video download: the url comes from the clipboard (which the client can set)
 * => only accept plain http(s) urls without white space or control characters,
 *    so that it can't be turned into an option for yt-dlp in e4v (e.g. --exec)
 */
int IsSafeURL(const char *u)
{
	const unsigned char *p;
	if (strncmp(u, "http://", 7) && strncmp(u, "https://", 8)) return 0;
	for (p = (const unsigned char*)u; *p; p++)
		if (*p <= ' ' || *p == 0x7f) return 0;
	return 1;
}

/* download and convert the video of url with e4v (in the background)
 * if the site is in urls.txt
 * => returns 1 if started, 0 if the site is not in the list, -1 if refused
 */
int StartVideoDownload(char *url)
{
	int pos;
	char e4v_path[AVS_FILELEN], quality[8], avg[8], max[8];

	if (!(pos = URLInList(url))) return 0;
	if (!IsSafeURL(url))
	{
		printf("Video download refused: not a plain http(s) url\n");
		return -1;
	}
	/* e4v is started without a shell: the url is passed as one argument */
	snprintf(e4v_path, sizeof(e4v_path), "%s/e4v", pwd_path);
	snprintf(quality, sizeof(quality), "%u", OPTION_downloadquality);
	snprintf(avg, sizeof(avg), "%u", OPTION_videobitrateavg);
	snprintf(max, sizeof(max), "%u", OPTION_videobitratemax);
	char *argv[] = { "/bin/bash", e4v_path, url, list2d[pos-1][1], quality, avg, max, NULL };
	printf("extract_cmd: %s '%s' %s %s %s %s\n", e4v_path, url, list2d[pos-1][1], quality, avg, max);
	SpawnDetached(argv);
	return 1;
}

void reinitvars(void)
{
	OPTION_downloadquality=1; // medium
}

/* XShmAttach() reports a failure (e.g. on a remote display) as an X error */
static int xshm_attach_failed;
static int XShmAttachErrorHandler(Display *display, XErrorEvent *event)
{
	xshm_attach_failed = 1;
	return 0;
}

uint8_t XShmAvailable(Display *dis)
{
	uint8_t r;
	int major = 0, minor = 0;
    Bool pixmaps = 0;
    r = XShmQueryVersion(dis, &major, &minor, &pixmaps);
    if (OPTION_verbose>=1)
    {
    	printf("SHM Version %d.%d, Pixmaps supported: %s\n",
        	   major, minor,
        	   pixmaps ? "yes" : "no");
	}
	return r;
}

/* ApolloVNCServer 
 * => main function 
 */

int main(int argc , char *argv[])
{
	/* a client that closes its socket while a frame is still being sent
	 * must not kill the server: send() returns an error instead */
	signal(SIGPIPE, SIG_IGN);
	/* install-avnc: the VNC password from stdin to ~/.vnc/passwd */
	if (argc == 2 && !strcmp(argv[1], "storepasswd")) return StorePasswd();
    /* variables */
    /* sockets and buffers */
	int socket_desc , client_sock = -1 , read_size;
	struct sockaddr_in server , client;
	char* to_be_sent;
    uint32_t send_size, client_ip;
    char first_message[256];
	int yes=1;
	socklen_t scklen=0;
	
    /* headers */
    struct MessageHeader mh;
    struct ConnectionHeader ch;
   
    char ip_rejected=0;
    
    /* X11, mouse, events etc. */
    struct MPP* actmpp;
	struct ClipText* clip=NULL;
    FILE *fh;
	char file_str[AVS_FILELEN];
	transindex=0;
    uint8_t transmission_format;
    uint64_t loopcount=0, clipcount;
    uint8_t scaling_on=0;
    //uint16_t scrwidth, scrheight;
	
	transindex=0;
	
    //printf("sizeof(mh): %u\n", sizeof(mh));
	
	InitYUV3Tables();

	/* init clipboard and video */
	InitClip();

	/* set correct path */
	// home directory seems to be a safe value (always set to /home/user when a program is launched under user login !?)
	{
		const char *h = getenv("HOME");
		if (!h || !*h)
		{
			printf("HOME is not set - aborting.\n");
			return 1;
		}
		if (strlen(h) >= sizeof(home_directory) - 64)
		{
			printf("HOME is too long (max. %u characters) - aborting.\n", (unsigned)(sizeof(home_directory) - 64));
			return 1;
		}
		strcpy(home_directory, h);
	}

	// adapt pwd based on install_pwd		
	snprintf(file_str, sizeof(file_str), "%s/.avnc/install_pwd", home_directory);

	fh=fopen(file_str,"r");
    if (fh==NULL) 
	{
		printf("Error loading PWD from installer\nCertain features (like video download) might not work.\n");
	}
	else
	{
		if (fgets(pwd_path, sizeof(pwd_path), fh))
			pwd_path[strcspn(pwd_path, "\r\n")] = 0; // remove \n from echo (installer)
		else
			pwd_path[0] = 0;
		//printf("pwd read from file .avnc/install_pwd: >%s<\n", pwd_path);
		fclose(fh);		
	}	

	// debug
/*	char debug_file_str[100];	
	FILE *debug_file;
	sprintf(debug_file_str,"%s/debug_file", home_directory);	
	debug_file=fopen(debug_file_str,"w");
	printf("debug_file: %u\n", debug_file);
	if (debug_file)
	{
		printf("write debug file ...\n");
		fprintf(debug_file, "PWD: %s\n", pwd_path);
		fprintf(debug_file, "HOME: %s\n", home_directory);
		fclose(debug_file);
	}
	else
	{
		printf("Could not open debug file\n");
	}
*/

	// full filenames with paths
	/* the media folder (since A25: ~/Downloads/ApolloVNC instead of ~/Downloads) */
	{
		char dir[AVS_FILELEN];
		static const char *old[] = { "avnctmpdld.mpg", "avnctmpdld.mp3", "avnctmpdld.webm",
		                             "avnctmpdld.webm.mp4", "avnctmpdld.webm.mkv" };
		unsigned i;
		snprintf(dir, sizeof(dir), "%s/Downloads", home_directory);
		mkdir(dir, 0755);
		snprintf(dir, sizeof(dir), "%s/" AVNC_MEDIA_DIR, home_directory);
		if (mkdir(dir, 0755) == 0) printf("Media folder created: %s\n", dir);
		/* the temporary files of older versions in ~/Downloads (the saved
		 * copies 0.mpg ... stay where they are) */
		for (i = 0; i < sizeof(old) / sizeof(old[0]); i++)
		{
			snprintf(dir, sizeof(dir), "%s/Downloads/%s", home_directory, old[i]);
			unlink(dir);
		}
	}
	snprintf(video_target_file, sizeof(video_target_file), "%s/" AVNC_MEDIA_DIR "/avnctmpdld.mpg", home_directory);
	snprintf(audio_target_file, sizeof(audio_target_file), "%s/" AVNC_MEDIA_DIR "/avnctmpdld.mp3", home_directory);
	snprintf(urls_list_file, sizeof(urls_list_file), "%s/urls.txt", pwd_path);		
	LoadVideoDescriptors(urls_list_file);

	/* startup */
	PrintVersion();
    ReadShellArgs(argc, argv);
	CheckPasswordFile();
	/* once: the server restarts after each client with "goto again" */
	if (OPTION_discovery) StartDiscovery(rfb_port, vnc_port, authentification);
	/* after the responder was started: it gets no signal handlers */
	LowResSetup(OPTION_lowres);

	// run startup script
	if (OPTION_runstartupscript)
	{
		char startup_cmd[AVS_FILELEN];
		snprintf(startup_cmd, sizeof(startup_cmd), ". %s/startup-script", pwd_path);
		if (OPTION_verbose>=1) printf("Executing startup script ... \n%s\n", startup_cmd);
		system(startup_cmd);
	}

	
again:
	/* make sure modifiable variables
	 * have a correct value
	 * (even when server is restarted)
	 */
	 
	reinitvars();
	
	DiscoverySetBusy(0);
	/* x11vnc handles keyboard / mouse events (headless setup) */
    StartX11VNC(); 

    /* X11 */
    Display *dis=XOpenDisplay((char *)0);
    Screen *scr = XDefaultScreenOfDisplay(dis);
    Drawable drawable = XDefaultRootWindow(dis);
    XImage *image=NULL, *old_image=NULL, *very_old_image=NULL;
    	
    system("echo ' ' | xclip -selection clipboard");
	//printf("dummy clipboard set\n"); // segmentation fault if clipboard does not exist

	// check if shared memory extension for X11 is available
	if (OPTION_xshm)
	{
		OPTION_xshm = XShmAvailable(dis);
	}
    /* allocate memory */
	AllocBuffers(scr);

	/* establish connection */
	/* socket */
	socket_desc = socket(PF_INET , SOCK_STREAM , IPPROTO_TCP);	
	if (socket_desc == -1) printf("Could not create socket\n");
	else if (OPTION_verbose>=1) printf("Socket created\n");
	/* programs started with system() (x11vnc, xclip, ...) must not inherit the socket */
	fcntl(socket_desc, F_SETFD, FD_CLOEXEC);
	
    /* set TCP_NODELAY (also set on the client socket after accept()) */
    int nodelay = 1;
    if (setsockopt(socket_desc, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay)) < 0)
    	printf("setsockopt() failed\n");
#ifdef TCP_QUICKACK							/* Linux only */
    int ackflag = 1;
    if (setsockopt(socket_desc, IPPROTO_TCP, TCP_QUICKACK, &ackflag, sizeof(ackflag)) < 0)
    	printf("setsockopt() failed\n");
#endif
	if (setsockopt(socket_desc, SOL_SOCKET, SO_REUSEADDR|SO_REUSEPORT, &yes, sizeof(int)) < 0)
        printf("setsockopt() failed\n");
        
	/* address and port */
	server.sin_family = AF_INET;
	server.sin_addr.s_addr = INADDR_ANY;
	server.sin_port = htons(rfb_port); 

retry:
	/* bind */
	if (bind(socket_desc,(struct sockaddr *)&server, sizeof(server)) < 0)
	{
		perror("bind failed. Error - retry in 5 secs...");
		//sleep(5);		
		StopX11VNC();
		sleep(5);
		goto retry; // eternally ... and instead of return 1;
	}
	else if (OPTION_verbose>=1) printf("bind done\n");
	
	/* listen */
	listen(socket_desc , 3);
	if (OPTION_verbose>=1) printf("Waiting for incoming connections...\n");
	
	/* switched to the lower resolution, but the client did not come back */
	if (LowResWait(socket_desc, 15))
	{
		res_changed = 1;
		goto abort;
	}
	/* accept */
	scklen = sizeof(struct sockaddr_in);
	client_sock = accept(socket_desc, (struct sockaddr *)&client, (socklen_t*)&scklen);
	if (client_sock < 0)
	{
		perror("accept failed");
		return 1;
	}
	DiscoverySetBusy(1);
	/* xclip keeps running in the background: it must not hold the client's socket */
	fcntl(client_sock, F_SETFD, FD_CLOEXEC);
	/* no Nagle delay: each frame is sent as header + data, the client only asks
	 * for the next frame when the whole frame has arrived */
	if (setsockopt(client_sock, IPPROTO_TCP, TCP_NODELAY, &nodelay, sizeof(nodelay)) < 0)
		printf("setsockopt(TCP_NODELAY) failed\n");

	client_ip = client.sin_addr.s_addr;
	ip_rejected = CheckClientIP(client_ip);

	/* resolution changed while waiting: buffers and x11vnc still have the old
	 * size => restart without an answer (the client tries again) */
	if (RootSizeChanged(dis, scr->width, scr->height))
	{
		printf("Resolution changed - restarting.\n");
		goto abort;
	}
	/* lowres: switch for the Amiga, then restart with the new size (the
	 * client tries again, as after a resolution change) */
	if (!ip_rejected && LowResSwitch())
	{
		res_changed = 1;
		goto abort;
	}

	/* send answer to avc: 
	 * => connection accepted or rejected 
	 */
	if (send_all(client_sock, &ip_rejected, sizeof(ip_rejected)) != sizeof(ip_rejected)) goto abort;
	if (ip_rejected) goto abort;
	
	/* get first message from client */
	/* => contains the name of a program to start (PROGRAM=name), it is only
	 *    started if it is listed in the allowlist file (see RunAllowedProgram())
	 * => string of fixed size: 256 bytes maximum (text: bytes 0-241) */
	/* => for simplicity (laziness) certain values are transmitted inside of this 1st text buffer, namely:
	 * (1) transmission_format <=> position 255 (last byte)
	 * (2) clippboard frequency <=> position 254 (byte)
     * (3) boolean video playback <=> position 253 (byte)
     * other transmitted values as in the code
	 */ 
	read_size = recv_all(client_sock, first_message, 256);
	if (read_size != 256)
	{
		printf("Incomplete first message from client (%d bytes) - aborting.\n", read_size);
		goto abort;
	}
	{
		/* text part ends at byte 242 (the client sets it to 0, but don't trust it) */
		char program[243];
		memcpy(program, first_message, 242);
		program[242] = 0;
		if (strlen(program)>0)
		{
			if (OPTION_verbose>=9) printf("1st message: %s\n", program);
			RunAllowedProgram(program);
		}
	}
	/* every field is one byte (unsigned) - except scalewidth/-height:
	 * the client sends them little-endian, byte by byte (249/250, 251/252)
	 * => assemble them byte by byte too (correct on big-endian AmigaOS, no unaligned access)
	 */
	{
		const uint8_t *fm = (const uint8_t*)first_message;
		transmission_format = fm[255];
		if (OPTION_verbose>=1) printf("transmission_format: %u\n", transmission_format);
		OPTION_clipcheck = fm[254];
		clipcheck_session = OPTION_clipcheck ? OPTION_clipcheck : 24;
		client_caps = 0;
		if (OPTION_verbose>=1) printf("clipboard frequency: %u\n", OPTION_clipcheck);
		OPTION_videoplayback = fm[253];
		if (OPTION_verbose>=1) printf("video playback: %u\n", OPTION_videoplayback);
		OPTION_scalewidth = fm[249] | (fm[250] << 8);
		OPTION_scaleheight = fm[251] | (fm[252] << 8);
		OPTION_serverstop = fm[248];
		OPTION_remotepointer = fm[247];		// one byte: reading 16 bits here took in serverstop (248)
		OPTION_downloadquality = fm[246];
		OPTION_videobitrateavg = (uint16_t)fm[245] * 100;
		OPTION_videobitratemax = (uint16_t)fm[244] * 100;
		/* fm[243]: flags (older clients: gamma, always 0) */
		InitYUV4Tables(fm[243] & FM243_YUV4_NATIVE);
		OPTION_scalemode = (fm[242] == SCALE_RAW) ? SCALE_RAW : SCALE_SMOOTH;	/* older clients: 0 */
	}
	
	/* scaling: 0xffff (or 0) = not active, only downscaling
	 * (a value >= the server resolution keeps that axis 1:1) */
	if (!OPTION_scalewidth) OPTION_scalewidth = 0xffff;
	if (!OPTION_scaleheight) OPTION_scaleheight = 0xffff;
	if ((OPTION_scaleheight != 0xffff) || (OPTION_scalewidth != 0xffff)) 
	{
		if (OPTION_scalewidth>=scr->width) OPTION_scalewidth=scr->width;
		if (OPTION_scaleheight>=scr->height) OPTION_scaleheight=scr->height;
		if ((OPTION_scalewidth == scr->width) && (OPTION_scaleheight == scr->height))
		{
			// printf("Scaling disabled.\n");
			OPTION_scalewidth=0xffff;
			OPTION_scaleheight=0xffff;
			scrwidth = scr->width;
			scrheight = scr->height;
			scaling_on=0;
		}
		else if (ScalerInit(&scaler, scr->width, scr->height, OPTION_scalewidth, OPTION_scaleheight, OPTION_scalemode))
		{
			printf("Scaling: out of memory - scaling disabled.\n");
			OPTION_scalewidth=0xffff;
			OPTION_scaleheight=0xffff;
			scrwidth = scr->width;
			scrheight = scr->height;
			scaling_on=0;
		}
		else
		{
			scaling_on=1;
			scrwidth = OPTION_scalewidth;
			scrheight = OPTION_scaleheight;
			if (OPTION_verbose>=1) printf("Scaling %ux%u => %ux%u (%s)\n", scr->width, scr->height,
				scrwidth, scrheight, OPTION_scalemode == SCALE_RAW ? "raw" : "smooth");
		} 
	}
	else
	{
		scaling_on=0;
		scrwidth = scr->width;
		scrheight = scr->height;
	}
	if (OPTION_verbose>=1) printf("scalewidth: %u\n", OPTION_scalewidth);
	if (OPTION_verbose>=1) printf("scaleheight: %u\n", OPTION_scaleheight);
	
	/* set generic function (encodings) */
	SetGenericFunctionToTransmissionFormat(transmission_format);
	if (!TransformGeneric) goto abort;

	/* padding (see PAD_WIDTH) */
	vis_width = scrwidth;
	scrwidth = PAD_WIDTH(vis_width);
	pad_on = (scrwidth != vis_width);
	if (pad_on)
	{
		memset(padbuf, 0, (size_t)scrwidth * scrheight * 4);	/* black right edge */
		if (OPTION_verbose>=1) printf("Width %u padded to %u (multiple of 16)\n", vis_width, scrwidth);
	}

	/* send connection header */
	if (scaling_on || pad_on)
	{
		// adapt screen / buffer size
		scrsize = scrwidth*scrheight; 
		chunksize = 16*scrwidth; 
		msgsize = scrsize*4+32;
    }
	
	/* current resolution */
	ch.rx=htons(scrwidth); 
	ch.ry=htons(scrheight);
	
	/* original resolution */
	ch.ox=htons(scr->width);
	ch.oy=htons(scr->height);

	actmpp=ReadMousePointerPosition(dis);
	/* mx, my: the version of the server (see avnc_proto_version.h), not the
	 * mouse position (no client used it) */
	ch.mx=htons(AVNC_VERSION_MAGIC);
	ch.my=htons(AvncVersionCode());
	/* timestamp */
	avnc_time = time(NULL);
	avnc_tm = *localtime(&avnc_time);
	sprintf(timestr,"%04u%02u%02u\n", avnc_tm.tm_year+1900, avnc_tm.tm_mon+1, avnc_tm.tm_mday);
	timelong=atoi(timestr);
	ch.timestamp = htonl(timelong); //20260411);
	//printf("now: %d-%02d-%02d %02d:%02d:%02d\n", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
	if (send_all(client_sock, &ch, sizeof(ch)) != sizeof(ch))
	{
		printf("Sending connection header failed - aborting.\n");
		goto abort;
	}
	
	/*** main communication loop ***/
	loopcount = 0;
	clipcount = 0;

//#ifdef WRONG	

	// prepare xshm (if available)
    XVisualInfo vinfo;
	XWindowAttributes attributes;
    XShmSegmentInfo shminfo;
    XImage *XShmImage = NULL;
    
	if (OPTION_xshm)
	{
    	XMatchVisualInfo(
        	dis,
        	XDefaultScreen(dis),
        	24,
        	TrueColor,
        	&vinfo);

    	XGetWindowAttributes(
        	dis,
        	DefaultRootWindow(dis),
        	&attributes);

		XShmImage = XShmCreateImage(
        	dis, vinfo.visual, 24, ZPixmap, NULL,
        	&shminfo,
        	attributes.width,
        	attributes.height);

		shminfo.shmid = -1;
		shminfo.shmaddr = (char *)-1;
		if (XShmImage)
		{
    		shminfo.shmid = shmget(
        		IPC_PRIVATE,
        		XShmImage->bytes_per_line * XShmImage->height,
        		IPC_CREAT | 0600);
			if (shminfo.shmid >= 0) shminfo.shmaddr = shmat(shminfo.shmid, 0, 0);
		}
    	shminfo.readOnly = False;

		if (shminfo.shmaddr != (char *)-1)
		{
			XErrorHandler old_handler;

			XShmImage->data = shminfo.shmaddr;
			xshm_attach_failed = 0;
			old_handler = XSetErrorHandler(XShmAttachErrorHandler);
    		if (!XShmAttach(dis, &shminfo)) xshm_attach_failed = 1;
    		XSync(dis, False);					/* the X server has attached (or reported the error) */
			XSetErrorHandler(old_handler);
		}
		else xshm_attach_failed = 1;

		/* the segment goes away when the last process detaches:
		 * no leftover segment even if the server is killed */
		if (shminfo.shmid >= 0) shmctl(shminfo.shmid, IPC_RMID, 0);

    	if (xshm_attach_failed)
    	{
    		printf("XShm not usable - falling back to XGetImage() instead of XShmGetImage()\n");
			if (shminfo.shmaddr != (char *)-1) shmdt(shminfo.shmaddr);
			if (XShmImage)
			{
				XShmImage->data = NULL;
				XDestroyImage(XShmImage);
				XShmImage = NULL;
			}
    		OPTION_xshm=0;
    	}

	}

	gettimeofday(&globalstart, NULL);
#ifdef HEARTBEAT
	gettimeofday(&last_heartbeat, NULL);
	heartbeat_started=1;
#endif
	
    do {
		// printf("begin main loop\n");
		/* resolution changed: tell the client (it reconnects), then restart
		 * => the new session reads the new size (buffers, x11vnc, header) */
		if (RootSizeChanged(dis, scr->width, scr->height))
		{
			struct MessageHeader rmh;
			memset(&rmh, 0, sizeof(rmh));
			rmh.info_flags = htonl(AVNC_RES_CHANGED);
			send_all(client_sock, &rmh, sizeof(rmh));
			printf("Resolution changed - the client reconnects.\n");
			res_changed = 1;
			read_size = 0;
			goto terminate;
		}
    	if (OPTION_timing & (1 << 0)) startclock(0);
        /* get X11 image 
		 * => aka "screenshot" desktop (without mouse pointer) 
		 */
        if (OPTION_timing & (1 << 1)) startclock(1);
		if (!OPTION_xshm)
		{
			 image = XGetImage(dis, drawable, 0, 0, scr->width, scr->height, AllPlanes, ZPixmap);
		}
		else 
		{
			XSync(dis, False);
			XShmGetImage(dis, DefaultRootWindow(dis)/*drawable*/, XShmImage, 0, 0, AllPlanes); //)) printf("r=%u", r);
			image=XShmImage;
		}
		
		// native mouse pointer
		if (OPTION_remotepointer)
		{
			// get mouse pointer
			/*
				typedef struct {
				    short           x, y;
				    unsigned short  width, height;
				    unsigned short  xhot, yhot;
				    unsigned long   cursor_serial;
				    unsigned long   *pixels;
				    #if XFIXES_MAJOR >= 2
				    Atom            atom;           // Version >= 2 only
				    const char      *name;          // Version >= 2 only
				    #endif
				} XFixesCursorImage;
			*/
#define FFMAX(a,b) ((a) > (b) ? a : b)
#define FFMIN(a,b) ((a) < (b) ? a : b)

			XFixesCursorImage *xcim = XFixesGetCursorImage(dis);
			if (xcim) 
			{ 
				/*
				  X11GrabContext *s = s1->priv_data;
				       int x_off    = s->x_off;
				       int y_off    = s->y_off;
				       int width    = s->width;
				       int height   = s->height;
				       Display *dpy = s->dpy;
				       XFixesCursorImage *xcim;
				       int x, y;
				       int line, column;
				       int to_line, to_column;
				       int pixstride = image->bits_per_pixel >> 3;
				*/
		  		int width=image->width;
		  		int height=image->height;
		  		int x_off=0, y_off=0;
		  		int pixstride=image->bits_per_pixel>>3;
		  		uint8_t *pix = (uint8_t*)image->data;
	  		 
		  		int x = xcim->x - xcim->xhot;
  				int y = xcim->y - xcim->yhot;
  				
  				int to_line   = FFMIN((y + xcim->height), (height + y_off));
  				int to_column = FFMIN((x + xcim->width),  (width  + x_off));
			
				// blit it into image
			
				for (int line = FFMAX(y, y_off); line < to_line; line++) 
				{
					for (int column = FFMAX(x, x_off); column < to_column; column++) 
					{
  			
  						int xcim_addr  = (line  - y)     * xcim->width + column - x;
  						int image_addr = ((line - y_off) * width       + column - x_off) * pixstride;
						int r          = (uint8_t)(xcim->pixels[xcim_addr] >>  0);
  						int g          = (uint8_t)(xcim->pixels[xcim_addr] >>  8);
  						int b          = (uint8_t)(xcim->pixels[xcim_addr] >> 16);
		  				int a          = (uint8_t)(xcim->pixels[xcim_addr] >> 24);
  				
 						// a=255; // transparency (alpha channel)
  						if (a == 255) 
  						{
  							pix[image_addr + 0] = r;
  							pix[image_addr + 1] = g;
  							pix[image_addr + 2] = b;
  						} 
  						else if (a) 
  						{
  							/* pixel values from XFixesGetCursorImage come premultiplied by alpha */
  							pix[image_addr + 0] = r + (pix[image_addr + 0] * (255 - a) + 255 / 2) / 255;
  							pix[image_addr + 1] = g + (pix[image_addr + 1] * (255 - a) + 255 / 2) / 255;
  							pix[image_addr + 2] = b + (pix[image_addr + 2] * (255 - a) + 255 / 2) / 255;
  						}
			 		}
				}
			}
			XFree(xcim);
			xcim = NULL;
		
		}	
		if (OPTION_timing & (1 << 1)) stopclock(1,"XGetImage: ", 0);
		
		/* scale image: straight into padbuf (lines of scrwidth pixels,
		 * the padded right edge stays black) */
		if (OPTION_timing & (1 << 2)) startclock(2);
		if (scaling_on) ScaleFrame(&scaler, (const uint8_t*)image->data, (size_t)image->bytes_per_line,
		                           padbuf, (size_t)scrwidth * 4);
		if (OPTION_timing & (1 << 2)) stopclock(2,"Scaling:   ", 0);

        if (OPTION_timing & (1 << 3)) startclock(3);      
		if (OPTION_clipcheck)
		{
//			printf("BEFORE: GetClipText()\n");
			if (clipcount % OPTION_clipcheck == 0) 
			{
 //				if (clip)
 //				{
 //   				free(clip->text);
 //   				free(clip);
 //   				clip = NULL;
 //				}
				clip = GetClipText(dis);
//			
			}
			//printf("AFTER: GetClipText()\n");
		}
		if (OPTION_timing & (1 << 3)) stopclock(3,"Checkclip: ", 0);
		
        /* x11 mouse position */
        actmpp=ReadMousePointerPosition(dis);

	    mh.mx=htons(actmpp->x);
	    mh.my=htons(actmpp->y);

        /* transform */
        if (OPTION_timing & (1 << 4)) startclock(4);

		/* scaled: the frame is in padbuf already
		 * padded width: lines into padbuf (its right edge stays black) */
		uint8_t *tsrc = (uint8_t*)image->data;
		if (scaling_on) tsrc = padbuf;
		else if (pad_on)
		{
			for (int line = 0; line < scrheight; line++)
				memcpy(padbuf + (size_t)line * scrwidth * 4, tsrc + (size_t)line * image->bytes_per_line, (size_t)vis_width * 4);
			tsrc = padbuf;
		}

        if ((transmission_format>=VNC_RGB16) && (transmission_format <= VNC_RGB9))
        {
        	transbuf_size[transindex] = TransformGeneric(
        										(unsigned char*)tsrc,
        										scrsize,
        										(unsigned char*)transbuf[transindex],
        										NULL);   
        }
        else
        { 
        	transbuf_size[transindex] = TransformGeneric(
        										(unsigned char*)tsrc,
        										scrsize,
        										(unsigned char*)transbuf[transindex],
        										(unsigned char*)uvbuf);   
		}
		
        /* copy transformed_buffer to image data (necessary for comparison ...) (obsolete) */
		// memcpy(image->data,transformed_buffer,scrsize*4);	

		if (OPTION_timing & (1 << 4)) stopclock(4,"Transform: ", 0);
		
        /* compress */
        if (OPTION_timing & (1 << 5)) startclock(5);
        if (loopcount==0)
        {
            /* first run = 1st image to be sent => use (full) standard run-length encoding (rle) */
            transformed_size=transbuf_size[transindex];
            compressed_size = nsrle(transbuf[transindex], NULL, markers, compressed, transbuf_size[transindex]); 
            
        }
        else 
        {
            /* subsequent images => use skipping rle (srle) */
       		if ((transmission_format>=VNC_RGB16) && (transmission_format <= VNC_RGB9))
       		{
				compressed_size = nsrle(
									transbuf[transindex],
									transbuf[transindex ? 0 : 1],
									markers,
									compressed,
									transbuf_size[transindex]);									
			}
			else
			{
				//printf("compression: transbuf_size=%u\n",transbuf_size[transindex]);
           		compressed_size = onsrle(
								(uint8_t*)transbuf[transindex], 
								(uint8_t*)transbuf[transindex ? 0 : 1], 
								(uint8_t*)markers,
								(uint8_t*)compressed, 
								transbuf_size[transindex]);
        	}
        }
        loopcount++;
        
        if (OPTION_timing & (1 << 5)) stopclock(5,"Compress:  ", 0);
        if (compressed_size > transformed_size) printf("(o)nsrle: compressed_size > transformed_size [%u > %u] !!!\n",
        	compressed_size, transformed_size);
            
        /*** prepare and send data ***/
		if (OPTION_timing & (1 << 6)) startclock(6);

		send_size = compressed_size;	
		if (OPTION_verbose>=5) printf("send_size: %u\n", send_size);	    
	    mh.decoding_hint = htons(0); // keep this for scrolling info eventually (better compression)
		to_be_sent = compressed;

		// add clipboard at the end if there is one
		if (OPTION_clipcheck)
		{
			if ((clipcount % OPTION_clipcheck == 0) && (clip))
			{
				// there is new clipboard content
				mh.clip_size = htonl(clip->size);
				memcpy(to_be_sent+send_size, clip->text,clip->size);
				send_size += clip->size;	
			
				/* video playback is coupled to clipboard:
				 * (1) user copies url to clipboard
				 * (2) ApolloVNCServer then checks if this url is in a list of video sites (url.txt)
				 * (3) if true => download and convert video
				 */
				if (OPTION_videoplayback) StartVideoDownload(clip->text);
			} else mh.clip_size = 0;
		}

		// send header (with sizes and flags)
		mh.size = htonl(send_size); 
		mh.size_chk = htonl(send_size);
		if (OPTION_downloadquality < 3)
		{
			mh.info_flags = OPTION_videoplayback ? FileExists(video_target_file) : 0; 
		}
		else
		{
			mh.info_flags = OPTION_videoplayback ? FileExists(audio_target_file) : 0; 
		}
		if (client_caps) mh.info_flags |= htonl(AVNC_CAPS_LIVE);
		// a short send would put the client out of sync: drop the connection instead
		if (send_all(client_sock, &mh, sizeof(mh)) != sizeof(mh)) { read_size = 0; goto terminate; }

		// send data
		if (send_all(client_sock, to_be_sent, send_size) != (long)send_size) { read_size = 0; goto terminate; }

	    if (OPTION_timing & (1 << 6)) stopclock(6, "Sending:   ", 0);

#ifdef HEARTBEAT		
		// check heartbeat
		while ((read_size = recv(client_sock , client_message , 1 , MSG_DONTWAIT | MSG_PEEK)) <= 0) 
		{
			if (!heartbeat_ok()) 
			{
				goto terminate;
    		}
    	}    
    	
    	if (read_size>0) gettimeofday(&actual_heartbeat, NULL);
    	
    	while ((read_size = recv(client_sock , client_message , 1 , 0)) > 0) 
		{   
			printf("cmsg: %u read_size=%d\n", *(char*)client_message, read_size);
#else
		while ((read_size = recv(client_sock , client_message , 1 , 0)) > 0) 
		{   
#endif	
	   	//printf("cmsg: %d\n", *(char*)client_message);
	   	if (*(char*)client_message==COMMAND_NEXT) goto cont;
		else if (*(char*)client_message==COMMAND_NEWCLIP)
		{
			uint32_t clipsize, keep, rest;
			if (recv_all(client_sock, &clipsize, 4) != 4) goto terminate;
			clipsize = ntohl(clipsize);
			/* the size comes from the network: never write past clipbuffer
			 * (MAX_CLIPSIZE), read and drop what doesn't fit */
			keep = clipsize < MAX_CLIPSIZE ? clipsize : MAX_CLIPSIZE - 1;
			if (recv_all(client_sock, clipbuffer, keep) != (long)keep) goto terminate;
			for (rest = clipsize - keep; rest > 0; )
			{
				char drop[4096];
				int n = recv(client_sock, drop, rest < sizeof(drop) ? rest : sizeof(drop), 0);
				if (n <= 0) goto terminate;
				rest -= n;
			}
			clipbuffer[keep] = 0;
			Replace0CharsBySpace(clipbuffer, keep);
			if (keep>=20) *(clipbuffer+keep-20) = 0;
			CopyText2Clipboard(clipbuffer);
			SetClipType(CLIP_FROM_VAMPIRE);
		}
		else if (*(char*)client_message==COMMAND_DLD_QUALITY)
		{
			uint8_t p;
			if (recv_all(client_sock, &p, 1) != 1) goto terminate;
			OPTION_downloadquality = p;
			printf("OPTION_downloadquality=%u\n", OPTION_downloadquality);
		}
		else if (*(char*)client_message==COMMAND_MOVE_VIDEO)
		{
			uint8_t p;
			char cmd[2*AVS_FILELEN];
			if (recv_all(client_sock, &p, 1) != 1) goto terminate;
			if (OPTION_downloadquality<3)
				snprintf(cmd, sizeof(cmd), "cp '%s/" AVNC_MEDIA_DIR "/avnctmpdld.mpg' '%s/" AVNC_MEDIA_DIR "/%u.mpg'", home_directory, home_directory, p);
			else
				snprintf(cmd, sizeof(cmd), "cp '%s/" AVNC_MEDIA_DIR "/avnctmpdld.mp3' '%s/" AVNC_MEDIA_DIR "/%u.mp3'", home_directory, home_directory, p);
			printf("cmd: %s\n", cmd);				
			system(cmd);			
		}
		else if ((*(uint8_t*)client_message==COMMAND_FETCH_URL) || (*(uint8_t*)client_message==COMMAND_FETCH_URL_FS))
		{
			char url[1024];
			if (!OPTION_videoplayback) printf("Get: video playback is off (VIDEOPLAYBACK in ApolloVNCClient)\n");
			else if (FetchBrowserURL(dis, *(uint8_t*)client_message==COMMAND_FETCH_URL_FS, url, sizeof(url)))
			{
				if (StartVideoDownload(url) == 0) printf("Get: %s is not in urls.txt\n", url);
			}
		}
		else if (*(uint8_t*)client_message==COMMAND_RECONNECT)
		{
			/* the client connects again with other settings: restart, don't stop */
			if (OPTION_verbose>=1) printf("Client reconnects.\n");
			res_changed = 1;
			goto terminate;
		}
		else if (*(uint8_t*)client_message==COMMAND_CAPS) client_caps = 1;
		else if ((*(uint8_t*)client_message==COMMAND_SCALE_SMOOTH) || (*(uint8_t*)client_message==COMMAND_SCALE_RAW))
		{
			uint8_t m = (*(uint8_t*)client_message==COMMAND_SCALE_RAW) ? SCALE_RAW : SCALE_SMOOTH;
			if (scaling_on && (m != OPTION_scalemode))
			{
				/* same size, other filter: new tables (the old ones are freed first) */
				if (ScalerInit(&scaler, scr->width, scr->height, vis_width, scrheight, m) == 0) OPTION_scalemode = m;
				else if (ScalerInit(&scaler, scr->width, scr->height, vis_width, scrheight, OPTION_scalemode))
				{
					printf("Scaling: out of memory - closing the connection.\n");
					read_size = 0;
					goto terminate;
				}
				if (OPTION_verbose>=1) printf("Scaling mode: %s\n", OPTION_scalemode == SCALE_RAW ? "raw" : "smooth");
			}
			else OPTION_scalemode = m;
		}
		else if ((*(uint8_t*)client_message==COMMAND_PTR_ON) || (*(uint8_t*)client_message==COMMAND_PTR_OFF))
			OPTION_remotepointer = (*(uint8_t*)client_message==COMMAND_PTR_ON);
		else if (*(uint8_t*)client_message==COMMAND_CLIP_L2V_ON) OPTION_clipcheck = clipcheck_session;
		else if (*(uint8_t*)client_message==COMMAND_CLIP_L2V_OFF) OPTION_clipcheck = 0;
	    else if (*(uint8_t*)client_message==COMMAND_QUIT) goto terminate;	// uint8_t: as signed char 255 is -1 (never matched)
//#ifndef HEARTBEAT
		}
//#endif
		/* recv() <= 0: client gone (0) or error (-1) => don't keep sending frames */
		goto terminate;
cont:
		very_old_image = old_image;
		old_image=image;

		if (!OPTION_xshm)
		{
        	if (very_old_image)
        	{
           		XDestroyImage(very_old_image);
           		very_old_image = NULL;
        	}
        }
        else very_old_image=NULL;
        
        transindex = (transindex) ? 0 : 1;
	
		clipcount++;
		if (OPTION_timing & (1 << 0)) stopclock(0, "main loop: ", 1);
		
    } while (*(uint8_t*)client_message!=COMMAND_QUIT);

    /*** terminate ***/
terminate:
	gettimeofday(&globalstop, NULL);
	
	if (read_size == 0)
	{
		//if (OPTION_verbose>=1) printf("Client disconnected\n");
		fflush(stdout);
	}
	else if (read_size == -1)
	{
		perror("recv failed");
	}

	/* X11 free memory and close display */
	if (!OPTION_xshm)
	{
		// classic XGetImage()
		if (image!=NULL) 
		{
			XDestroyImage(image);
		}	
    }
    else
    {
    	// XShmGetImage()
    	XShmDetach(dis, &shminfo);
    	XDestroyImage(XShmImage);
    	shmdt(shminfo.shmaddr);
    	shmctl(shminfo.shmid, IPC_RMID, 0);
    }
    image=NULL;
    XCloseDisplay(dis); 
    dis = NULL;

abort:
	// show timing stats
	if (OPTION_timing)
	{ 
		printf("\n");	
		showclockstats();
		printf("XShm: %u\n", OPTION_xshm);
		printf("Time: %ld secs\n", (long)(globalstop.tv_sec - globalstart.tv_sec));
		printf("Frames: %llu\n", (unsigned long long)loopcount);
		
	}
	
	/* shutdown */	
	printf("Disconnect.\n");
	
	StopX11VNC();
    FreeBuffers();

	/* rejected client: the display was not closed yet */
	if (dis) XCloseDisplay(dis);
	dis = NULL;

    /* close sockets: the client's (was left open = CLOSE-WAIT, one leaked fd per session) and the listening one */   
	if (client_sock >= 0) close(client_sock);
	close(socket_desc);
	client_sock = -1;

	/* restart server */
	/* => avc can reconnect immediately if desired */
	/* => quick&dirty way to do that (thou shalt honor the goto in C ... :) */
	/* => use CTRL-C or KILL to stop avs */
	/* lowres: the session is over (not after the switch itself) */
	if (!LowResPending()) LowResRestore();
	sleep(1); // needed for ApolloOS

	/* the client reconnects after a resolution change: don't stop */
	if (OPTION_serverstop && !res_changed) 
	{
		printf("Shutting down server ...\n");
		goto serverstop;	
	}
	else
	{
		printf("Restarting ...\n");
		res_changed = 0;
	 	goto again;  
	}
serverstop:
	
//  FreeBuffers();
//	FreeClip();     // will never be reached (..)
}
