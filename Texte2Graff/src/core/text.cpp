#include "text.h"

namespace t2g
{
namespace
{
std::u32string Decode( const std::string& s )
{
	std::u32string out;
	const auto* p = reinterpret_cast< const unsigned char* >( s.data() );
	const size_t n = s.size();
	for( size_t i = 0; i < n; )
	{
		const unsigned char c = p[ i ];
		int len               = 0;
		char32_t cp           = 0;
		if( c < 0x80 )
		{
			cp  = c;
			len = 1;
		}
		else if( ( c & 0xE0 ) == 0xC0 )
		{
			cp  = c & 0x1F;
			len = 2;
		}
		else if( ( c & 0xF0 ) == 0xE0 )
		{
			cp  = c & 0x0F;
			len = 3;
		}
		else if( ( c & 0xF8 ) == 0xF0 )
		{
			cp  = c & 0x07;
			len = 4;
		}
		bool ok = len > 0 && i + len <= n;
		for( int k = 1; ok && k < len; ++k )
		{
			if( ( p[ i + k ] & 0xC0 ) != 0x80 )
				ok = false;
			else
				cp = ( cp << 6 ) | ( p[ i + k ] & 0x3F );
		}
		if( !ok )
		{
			out.push_back( c );// Latin-1
			i += 1;
		}
		else
		{
			out.push_back( cp );
			i += len;
		}
	}
	return out;
}

}// namespace

std::u32string NormalizeText( const std::string& utf8 )
{
	std::u32string out;
	bool space = true;// supprime les espaces de tête
	for( char32_t c : Decode( utf8 ) )
	{
		switch( c )
		{
		case U'‘':
		case U'’':
		case U'´':
		case U'`':
			c = U'\'';
			break;
		case U'«':
		case U'»':
		case U'“':
		case U'”':
			c = U'"';
			break;
		case U'–':
		case U'—':
			c = U'-';
			break;
		case U' ':
		case U' ':
		case U'\t':
		case U'\r':
		case U'\n':
			c = U' ';
			break;
		default:
			break;
		}
		if( c == U'…' )
		{
			out += U"...";
			space = false;
			continue;
		}
		if( c < 0x20 )
			continue;
		if( c == U' ' )
		{
			if( space )
				continue;
			space = true;
		}
		else
			space = false;
		out.push_back( c );
	}
	while( !out.empty() && out.back() == U' ' )
		out.pop_back();
	if( out.size() > kMaxChars )
		out.resize( kMaxChars );
	while( !out.empty() && out.back() == U' ' )
		out.pop_back();
	return out;
}

std::string ToUtf8( const std::u32string& s )
{
	std::string o;
	for( char32_t c : s )
	{
		if( c < 0x80 )
			o += char( c );
		else if( c < 0x800 )
		{
			o += char( 0xC0 | ( c >> 6 ) );
			o += char( 0x80 | ( c & 0x3F ) );
		}
		else if( c < 0x10000 )
		{
			o += char( 0xE0 | ( c >> 12 ) );
			o += char( 0x80 | ( ( c >> 6 ) & 0x3F ) );
			o += char( 0x80 | ( c & 0x3F ) );
		}
		else
		{
			o += char( 0xF0 | ( c >> 18 ) );
			o += char( 0x80 | ( ( c >> 12 ) & 0x3F ) );
			o += char( 0x80 | ( ( c >> 6 ) & 0x3F ) );
			o += char( 0x80 | ( c & 0x3F ) );
		}
	}
	return o;
}

}// namespace t2g
