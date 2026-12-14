#ifndef __MIN_STDBOOL_H__
#define __MIN_STDBOOL_H__

#include <Library/BaseLib.h>

/* C23 (GCC 15 default) makes bool/true/false keywords */
#if !defined(__STDC_VERSION__) || (__STDC_VERSION__ <= 201710L)
typedef BOOLEAN bool;

#define true TRUE
#define false FALSE
#endif

#endif
