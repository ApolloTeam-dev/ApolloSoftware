/**/
/*   playsid_lib.fd   © 1994 Per Håkan Sundell and Ron Birk*/
/**/
#pragma libcall PlaySidBase AllocEmulResource 1e 0
#pragma libcall PlaySidBase FreeEmulResource 24 0
#pragma libcall PlaySidBase ReadIcon 2a 9802
#pragma libcall PlaySidBase CheckModule 30 801
#pragma libcall PlaySidBase SetModule 36 09803
#pragma libcall PlaySidBase StartSong 3c 001
#pragma libcall PlaySidBase StopSong 42 0
#pragma libcall PlaySidBase PauseSong 48 0
#pragma libcall PlaySidBase ContinueSong 4e 0
#pragma libcall PlaySidBase ForwardSong 54 001
#pragma libcall PlaySidBase RewindSong 5a 001
#pragma libcall PlaySidBase SetVertFreq 60 001
#pragma libcall PlaySidBase SetChannelEnable 66 801
#pragma libcall PlaySidBase SetReverseEnable 6c 001
/**/
/* The following private function are subject to change in future releases.*/
/* Please do not use them.*/
/**/
#pragma libcall PlaySidBase SetTimeSignal 72 0802
#pragma libcall PlaySidBase SetTimeEnable 78 001
#pragma libcall PlaySidBase SetDisplaySignal 7e 0802
#pragma libcall PlaySidBase SetDisplayEnable 84 001
