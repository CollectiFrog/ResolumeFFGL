#pragma once
// Hasard déterministe : mêmes réglages => même tag, image par image.
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace t2g
{
// mulberry32, identique à la maquette.
class Rng
{
public:
	explicit Rng( uint32_t seed ) : a( seed ) {}
	float next()// [0, 1)
	{
		a += 0x6D2B79F5u;
		uint32_t t = a;
		t          = ( t ^ ( t >> 15 ) ) * ( t | 1u );
		t ^= t + ( t ^ ( t >> 7 ) ) * ( t | 61u );
		return float( ( t ^ ( t >> 14 ) ) >> 8 ) / 16777216.f;
	}
	float range( float lo, float hi ) { return lo + next() * ( hi - lo ); }
	float sym() { return next() * 2.f - 1.f; }// [-1, 1)
	float gauss()
	{
		const float u = 1.f - next(), v = next();
		return std::sqrt( -2.f * std::log( u ) ) * std::cos( 6.2831853f * v );
	}

private:
	uint32_t a;
};

inline uint32_t Hash( const std::string& s, uint32_t h = 2166136261u )
{
	for( unsigned char c : s )
		h = ( h ^ c ) * 16777619u;
	return h;
}

// Bruit 1D lissé, à table pseudo-aléatoire.
class Noise1
{
public:
	explicit Noise1( Rng& r ) : t( 256 )
	{
		for( float& v : t )
			v = r.sym();
	}
	float operator()( float x ) const
	{
		const float fl = std::floor( x );
		const int i    = int( fl );
		const float f = x - fl, u = f * f * ( 3.f - 2.f * f );
		const float a = t[ i & 255 ], b = t[ ( i + 1 ) & 255 ];
		return a + ( b - a ) * u;
	}

private:
	std::vector< float > t;
};

}// namespace t2g
