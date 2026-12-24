// SPDX-FileCopyrightText: 2026 Erin Catto
// SPDX-License-Identifier: MIT

#include "simd.h"

#include "platform.h"

#include <stdbool.h>
#include <stdint.h>

static b2AtomicInt b2_simdWidth;

#if defined( B2_SIMD_HAS_WIDTH_8 )

// Changed for b2d: the compiler asks the processor, without inline assembly.
static bool b2HasAVX2( void )
{
	__builtin_cpu_init();
	return __builtin_cpu_supports( "avx2" ) != 0;
}

#endif

static int b2DetectSIMDWidth( void )
{
#if defined( B2_SIMD_HAS_WIDTH_8 )
	return b2HasAVX2() ? 8 : 4;
#else
	return 4;
#endif
}

int b2GetSIMDWidth( void )
{
	int width = b2AtomicLoadInt( &b2_simdWidth );
	if ( width == 0 )
	{
		width = b2DetectSIMDWidth();
		b2AtomicStoreInt( &b2_simdWidth, width );
	}

	return width;
}

bool b2IsAVX2Available( void )
{
	return b2DetectSIMDWidth() == 8;
}

void b2SetSIMDWidth( int width )
{
	B2_ASSERT( width == 0 || width == 4 || width == 8 );
	if ( width == 8 && b2DetectSIMDWidth() != 8 )
	{
		width = 4;
	}

	b2AtomicStoreInt( &b2_simdWidth, width );
}
