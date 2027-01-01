/*
 * MemoryUtils.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */

#include "StdInc.h"
#include <vstd/MemoryUtils.h>

#ifdef __GLIBC__
#include <malloc.h>
#endif

namespace vstd
{
	void releaseUnusedMemory()
	{
		// glibc keeps freed memory in arenas of every thread, other allocators release it on their own
#ifdef __GLIBC__
		malloc_trim(0);
#endif
	}
}
