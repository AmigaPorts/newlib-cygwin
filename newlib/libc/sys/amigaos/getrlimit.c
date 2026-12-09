/* getrlimit and setrlimit for m68k-amigaos, which has no limits: the same
   answers as libnix's.  */
#include <sys/resource.h>

int getrlimit(int resource, struct rlimit *rlim) {
	rlim->rlim_cur = rlim->rlim_max = RLIM_INFINITY;
	return 0;
}

int setrlimit(int resource, struct rlimit *rlim) {
	return 0;
}
