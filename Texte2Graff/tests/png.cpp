// PNG RGB minimal (deflate « stocké », sans compression) : assez pour des images de contrôle.
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
uint32_t Crc( const uint8_t* d, size_t n, uint32_t c = 0xFFFFFFFFu )
{
	for( size_t i = 0; i < n; ++i )
	{
		c ^= d[ i ];
		for( int k = 0; k < 8; ++k )
			c = ( c >> 1 ) ^ ( 0xEDB88320u & ( 0u - ( c & 1u ) ) );
	}
	return c;
}
void Be32( std::vector< uint8_t >& v, uint32_t x )
{
	v.push_back( uint8_t( x >> 24 ) );
	v.push_back( uint8_t( x >> 16 ) );
	v.push_back( uint8_t( x >> 8 ) );
	v.push_back( uint8_t( x ) );
}
void Chunk( std::vector< uint8_t >& out, const char* type, const std::vector< uint8_t >& data )
{
	Be32( out, uint32_t( data.size() ) );
	std::vector< uint8_t > td( type, type + 4 );
	td.insert( td.end(), data.begin(), data.end() );
	out.insert( out.end(), td.begin(), td.end() );
	Be32( out, Crc( td.data(), td.size() ) ^ 0xFFFFFFFFu );
}
}// namespace

bool WritePng( const std::string& path, int w, int h, const std::vector< uint8_t >& rgb )
{
	std::vector< uint8_t > raw;
	raw.reserve( size_t( h ) * ( size_t( w ) * 3 + 1 ) );
	for( int y = 0; y < h; ++y )
	{
		raw.push_back( 0 );
		raw.insert( raw.end(), rgb.begin() + size_t( y ) * w * 3, rgb.begin() + size_t( y + 1 ) * w * 3 );
	}
	std::vector< uint8_t > z = { 0x78, 0x01 };
	uint32_t a = 1, b = 0;
	for( uint8_t c : raw )
	{
		a = ( a + c ) % 65521u;
		b = ( b + a ) % 65521u;
	}
	for( size_t i = 0; i < raw.size(); i += 65535 )
	{
		const size_t n = std::min< size_t >( 65535, raw.size() - i );
		z.push_back( i + n == raw.size() ? 1 : 0 );
		z.push_back( uint8_t( n ) );
		z.push_back( uint8_t( n >> 8 ) );
		z.push_back( uint8_t( ~n ) );
		z.push_back( uint8_t( ~n >> 8 ) );
		z.insert( z.end(), raw.begin() + i, raw.begin() + i + n );
	}
	Be32( z, ( b << 16 ) | a );

	std::vector< uint8_t > out = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
	std::vector< uint8_t > ihdr;
	Be32( ihdr, uint32_t( w ) );
	Be32( ihdr, uint32_t( h ) );
	ihdr.insert( ihdr.end(), { 8, 2, 0, 0, 0 } );
	Chunk( out, "IHDR", ihdr );
	Chunk( out, "IDAT", z );
	Chunk( out, "IEND", {} );
	FILE* f = std::fopen( path.c_str(), "wb" );
	if( !f )
		return false;
	const bool ok = std::fwrite( out.data(), 1, out.size(), f ) == out.size();
	std::fclose( f );
	return ok;
}
