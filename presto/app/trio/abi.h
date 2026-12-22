#include "a3000_plugin.h"
#if defined(__ARM_ARCH_8M_MAIN__)
_Static_assert(offsetof(struct a3000_io,local_files)==132,"local_files");
_Static_assert(offsetof(struct a3000_io,pilotlog_fresh)==136,"pilotlog_fresh");
_Static_assert(sizeof(struct a3000_io)==140,"ABI");
#endif
