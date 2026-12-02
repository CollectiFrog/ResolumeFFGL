#include "font.h"
#include <algorithm>
#include <cmath>

namespace t2g
{
namespace
{
struct ReliefStroke
{
	int offset, count;
};
struct ReliefGlyph
{
	int cp;
	float adv;
	int firstStroke, numStrokes;
};
#include "relief_data.inc"

constexpr float kRS = 21.f / 680.f;// unités de fonte -> unités Hershey

class ReliefFont final : public GlyphSource
{
public:
	const Glyph* GetGlyph( char32_t cp ) override
	{
		auto it = cache.find( cp );
		if( it != cache.end() )
			return it->second.get();
		const ReliefGlyph* rec = Find( cp );
		std::unique_ptr< Glyph > g;
		if( rec )
		{
			g    = std::make_unique< Glyph >();
			g->L = 0.f;
			g->R = rec->adv * kRS;
			std::vector< Stroke > st;
			for( int s = 0; s < rec->numStrokes; ++s )
			{
				const ReliefStroke& rs = kReliefStrokes[ rec->firstStroke + s ];
				Stroke o;
				o.reserve( rs.count );
				for( int k = 0; k < rs.count; ++k )
				{
					const float x = kReliefPoints[ 2 * ( rs.offset + k ) ], y = kReliefPoints[ 2 * ( rs.offset + k ) + 1 ];
					o.push_back( { x * kRS, 9.f - y * kRS } );
				}
				st.push_back( std::move( o ) );
			}
			g->st = OrderStrokes( std::move( st ) );
		}
		const Glyph* p = g.get();
		cache.emplace( cp, std::move( g ) );
		return p;
	}
	FontMetrics Metrics() override
	{
		FontMetrics m;
		m.bottom               = 9.f + 200.f * kRS;
		const ReliefGlyph* sp = Find( U' ' );
		m.space               = ( sp ? sp->adv : 280.f ) * kRS;
		return m;
	}
	float XScale( float largeurPercent ) const override { return largeurPercent / 100.f; }

private:
	static const ReliefGlyph* Find( char32_t cp )
	{
		const ReliefGlyph* b = std::begin( kReliefGlyphs );
		const ReliefGlyph* e = std::end( kReliefGlyphs );
		const ReliefGlyph* it = std::lower_bound( b, e, int( cp ), []( const ReliefGlyph& g, int c ) { return g.cp < c; } );
		return ( it != e && it->cp == int( cp ) ) ? it : nullptr;
	}
	std::unordered_map< char32_t, std::unique_ptr< Glyph > > cache;
};

}// namespace

std::unique_ptr< GlyphSource > MakeReliefFont()
{
	return std::make_unique< ReliefFont >();
}

std::vector< Stroke > OrderStrokes( std::vector< Stroke > st )
{
	struct Info
	{
		Stroke o;
		float x0, y0;
		bool horiz;
	};
	std::vector< Info > inf;
	for( Stroke& o : st )
	{
		if( o.empty() )
			continue;
		float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
		for( const Vec2& p : o )
		{
			x0 = std::min( x0, p.x );
			x1 = std::max( x1, p.x );
			y0 = std::min( y0, p.y );
			y1 = std::max( y1, p.y );
		}
		const size_t n    = o.size();
		const bool closed = n > 4 && std::hypot( o[ 0 ].x - o[ n - 1 ].x, o[ 0 ].y - o[ n - 1 ].y ) < 0.8f;
		const bool horiz  = ( x1 - x0 ) > 2.5f * ( y1 - y0 );
		if( closed )
		{
			size_t bi = 0;
			for( size_t i = 0; i < n; ++i )
				if( o[ i ].y < o[ bi ].y )
					bi = i;
			if( bi )
			{
				Stroke r( o.begin() + bi, o.end() - 1 );
				r.insert( r.end(), o.begin(), o.begin() + bi );
				r.push_back( r.front() );
				o = std::move( r );
			}
		}
		else if( n > 1 )
		{
			const float dx = o[ n - 1 ].x - o[ 0 ].x, dy = o[ n - 1 ].y - o[ 0 ].y;
			const bool rev = horiz ? dx < 0 : ( std::fabs( dy ) > std::fabs( dx ) * 0.5f ? dy < 0 : dx < 0 );
			if( rev )
				std::reverse( o.begin(), o.end() );
		}
		inf.push_back( { std::move( o ), x0, y0, horiz } );
	}
	std::stable_sort( inf.begin(), inf.end(), []( const Info& a, const Info& b ) {
		if( a.horiz != b.horiz )
			return !a.horiz;
		return a.horiz ? a.y0 < b.y0 : a.x0 < b.x0;
	} );
	std::vector< Stroke > out;
	out.reserve( inf.size() );
	for( Info& i : inf )
		out.push_back( std::move( i.o ) );
	return out;
}

}// namespace t2g
