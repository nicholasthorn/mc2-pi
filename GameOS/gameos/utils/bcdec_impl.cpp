// The one translation unit holding bcdec (thirdparty/bcdec), so it keeps the
// legacy warning flags. ktx2_decode.cpp calls it.

#define BCDEC_IMPLEMENTATION
#include "bcdec/bcdec.h"
