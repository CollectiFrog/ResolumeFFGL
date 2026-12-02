#include "tag.h"
#include "rng.h"
#include "text.h"

#include <algorithm>
#include <cmath>

namespace t2g
{
namespace
{
constexpr float kPi = 3.14159265f;

struct Pt
{
	float x, y;
};

struct RawStroke
{
	std::vector< Pt > o;
	bool thin = false;
	Gap gap   = Gap::Stroke;
};

std::vector< Pt > Bez( Pt a, Pt b, Pt c, Pt d, int n = 40 )
{
	std::vector< Pt > o;
	for( int i = 0; i <= n; ++i )
	{
		const float t = float( i ) / n, u = 1 - t;
		const float k0 = u * u * u, k1 = 3 * u * u * t, k2 = 3 * u * t * t, k3 = t * t * t;
		o.push_back( { k0 * a.x + k1 * b.x + k2 * c.x + k3 * d.x, k0 * a.y + k1 * b.y + k2 * c.y + k3 * d.y } );
	}
	return o;
}

// Retour à la ligne : une ligne jusqu'à 16 caractères, sinon deux lignes équilibrées sur un espace.
std::vector< std::u32string > Wrap( const std::u32string& t )
{
	if( t.size() <= 16 )
		return { t };
	std::vector< size_t > spaces;
	for( size_t i = 0; i < t.size(); ++i )
		if( t[ i ] == U' ' )
			spaces.push_back( i );
	if( spaces.empty() )
		return { t };
	size_t best = spaces[ 0 ];
	long bd     = 1L << 30;
	for( size_t sp : spaces )
	{
		const long d = std::labs( long( sp ) - long( t.size() - sp - 1 ) );
		if( d < bd )
		{
			bd   = d;
			best = sp;
		}
	}
	return { t.substr( 0, best ), t.substr( best + 1 ) };
}

// Catmull-Rom, rééchantillonné au pas « step ».
std::vector< float > Smooth( const std::vector< Pt >& o, float step )
{
	const int n = int( o.size() );
	std::vector< float > r;
	if( n < 2 )
	{
		r = { o[ 0 ].x, o[ 0 ].y, o[ 0 ].x + 0.6f, o[ 0 ].y + 0.4f };
		return r;
	}
	auto P = [ & ]( int i ) { return o[ std::clamp( i, 0, n - 1 ) ]; };
	for( int i = 0; i < n - 1; ++i )
	{
		const Pt a = P( i - 1 ), b = P( i ), c = P( i + 1 ), d = P( i + 2 );
		const int m = std::max( 1, int( std::ceil( std::hypot( c.x - b.x, c.y - b.y ) / step ) ) );
		for( int j = 0; j < m; ++j )
		{
			const float t = float( j ) / m, t2 = t * t, t3 = t2 * t;
			r.push_back( 0.5f * ( 2 * b.x + ( c.x - a.x ) * t + ( 2 * a.x - 5 * b.x + 4 * c.x - d.x ) * t2 + ( 3 * b.x - a.x - 3 * c.x + d.x ) * t3 ) );
			r.push_back( 0.5f * ( 2 * b.y + ( c.y - a.y ) * t + ( 2 * a.y - 5 * b.y + 4 * c.y - d.y ) * t2 + ( 3 * b.y - a.y - 3 * c.y + d.y ) * t3 ) );
		}
	}
	r.push_back( o[ n - 1 ].x );
	r.push_back( o[ n - 1 ].y );
	return r;
}

}// namespace

TagShape BuildTag( const std::u32string& text, const Params& prm, GlyphSource& font, int W, int H )
{
	TagShape shape;
	const bool art = prm.style == Style::Artistique;
	shape.seed     = Hash( ToUtf8( text ) + "|" + std::to_string( prm.variante ) + "|" + std::to_string( int( prm.police ) ) + "|" +
						   std::to_string( int( prm.style ) ) );
	Rng R( shape.seed );

	font.SetWidth( prm.largeur );
	const FontMetrics M = font.Metrics();
	const float xs      = font.XScale( prm.largeur );
	const auto lines    = Wrap( text );
	const float lineH   = ( M.bottom - M.cap ) * ( art ? 0.82f : 0.95f );
	const float dis     = prm.desordre / 100.f;
	const float sl      = std::tan( prm.inclinaison * kPi / 180.f ) + ( art ? 0.1f : 0.f );
	const float trk     = 21.f * prm.serrage / 100.f + ( art ? -2.f : 0.f );

	std::vector< RawStroke > S;
	struct LineInfo
	{
		float min, max, base;
	};
	std::vector< LineInfo > info;

	for( size_t li = 0; li < lines.size(); ++li )
	{
		const std::u32string& ln = lines[ li ];
		float x                  = 0.f;
		bool newWord = true, hasPrev = false;
		Pt prevEnd{ 0, 0 };
		const float off = float( li ) * lineH, base = off + M.base;
		const size_t from = S.size(), n = ln.size();
		for( size_t idx = 0; idx < n; ++idx )
		{
			const char32_t ch = ln[ idx ];
			const Glyph* g = ch == U' ' ? nullptr : font.GetGlyph( ch );
			if( !g )// espace, ou caractère absent de la police : remplacé par une espace
			{
				x += M.space * xs * ( art ? 0.8f : 1.f );
				newWord = true;
				hasPrev = false;
				continue;
			}
			if( g->st.empty() )
			{
				x += ( g->R - g->L ) * xs;
				continue;
			}
			const float sc = art ? ( idx == 0 ? 1.35f : idx == n - 1 ? 1.12f : 1.f + R.sym() * 0.15f * ( 0.5f + dis ) )
								 : 1.f + R.sym() * 0.06f * dis;
			const float w    = ( g->R - g->L ) * xs * sc;
			const float rise = art ? -x * 0.06f : 0.f;
			const float dy   = R.sym() * dis * 2.2f * ( art ? 1.4f : 1.f ) + rise;
			const float rot  = R.sym() * dis * 0.09f * ( art ? 1.5f : 1.f );
			const float cx = x + w / 2, pcy = base - 10.5f * sc, c = std::cos( rot ), s = std::sin( rot );
			const size_t first = S.size();
			for( const Stroke& st : g->st )
			{
				RawStroke rs;
				for( const Vec2& q : st )
				{
					const float ax = x + ( q.x - g->L ) * xs * sc - cx, ay = base + ( q.y - M.base ) * sc - pcy;
					float px       = cx + ax * c - ay * s;
					const float py = pcy + ax * s + ay * c + dy;
					px -= ( py - base ) * sl;
					rs.o.push_back( { px, py } );
				}
				S.push_back( std::move( rs ) );
			}
			S[ first ].gap = newWord ? ( li > 0 && idx == 0 ? Gap::Line : Gap::Word ) : Gap::Letter;
			const Pt o0    = S[ first ].o[ 0 ];
			if( art && !newWord && hasPrev && std::hypot( o0.x - prevEnd.x, o0.y - prevEnd.y ) < 26.f && R.next() < 0.65f )
			{
				const float mx = ( prevEnd.x + o0.x ) / 2, my = std::max( prevEnd.y, o0.y ) + 2.5f;
				RawStroke lig;
				lig.o    = Bez( prevEnd, { mx - 2, my }, { mx + 2, my }, o0, 14 );
				lig.thin = true;
				lig.gap  = Gap::None;
				S.insert( S.begin() + first, std::move( lig ) );
				S[ first + 1 ].gap = Gap::None;
			}
			prevEnd = S.back().o.back();
			hasPrev = true;
			x += w + trk;
			newWord = false;
		}
		float a = 1e9f, b = -1e9f;
		for( size_t i = from; i < S.size(); ++i )
			for( const Pt& p : S[ i ].o )
			{
				a = std::min( a, p.x );
				b = std::max( b, p.x );
			}
		if( from == S.size() )
			continue;
		const float sh = -( a + b ) / 2 + R.sym() * lineH * 0.15f * ( lines.size() > 1 ? 1.f : 0.f );
		for( size_t i = from; i < S.size(); ++i )
			for( Pt& p : S[ i ].o )
				p.x += sh;
		info.push_back( { a + sh, b + sh, base } );
	}
	if( S.empty() )
		return shape;

	if( art )// attaque allongée
	{
		std::vector< Pt >& o = S[ 0 ].o;
		const size_t k       = std::min< size_t >( o.size() - 1, 4 );
		const float dx = o[ k ].x - o[ 0 ].x, dy = o[ k ].y - o[ 0 ].y, l = std::max( 1e-3f, std::hypot( dx, dy ) );
		const float ux = dx / l, uy = dy / l;
		const Pt p0 = o[ 0 ];
		auto tail   = Bez( { p0.x - ux * 11 + uy * 4, p0.y - uy * 11 - ux * 4 + 3 }, { p0.x - ux * 7, p0.y - uy * 7 + 2 },
						   { p0.x - ux * 3, p0.y - uy * 3 }, p0, 12 );
		tail.pop_back();
		o.insert( o.begin(), tail.begin(), tail.end() );
	}
	if( prm.souligne && !info.empty() )
	{
		const LineInfo& l = info.back();
		const float yb = l.base + 2.5f, w = l.max - l.min;
		if( art )
		{
			const Pt tip{ l.max + 12, yb - 6 };
			RawStroke sw;
			sw.o   = Bez( { l.min - 3, yb + 1 }, { l.min + w * 0.3f, yb + 10 }, { l.max - w * 0.1f, yb + 8 }, tip );
			sw.gap = Gap::Word;
			S.push_back( std::move( sw ) );
			const float ang = std::atan2( tip.y - ( yb + 8 ), tip.x - ( l.max - w * 0.1f ) ), L = 5.f;
			RawStroke ar;
			ar.o = { { tip.x - L * std::cos( ang - 0.55f ), tip.y - L * std::sin( ang - 0.55f ) },
					 tip,
					 { tip.x - L * std::cos( ang + 0.55f ), tip.y - L * std::sin( ang + 0.55f ) } };
			S.push_back( std::move( ar ) );
		}
		else
		{
			RawStroke ul;
			ul.o = Bez( { l.max - 2, yb - 1 }, { l.max + 7, yb + 6 }, { l.min + w * 0.4f, yb + 7.5f }, { l.min - 4, yb + 2 } );
			ul.o.push_back( { l.min - 6, yb - 1.5f } );
			ul.gap = Gap::Word;
			S.push_back( std::move( ul ) );
		}
	}

	float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
	for( const RawStroke& s : S )
		for( const Pt& p : s.o )
		{
			x0 = std::min( x0, p.x );
			x1 = std::max( x1, p.x );
			y0 = std::min( y0, p.y );
			y1 = std::max( y1, p.y );
		}
	const float bcx = W * prm.posx / 100.f, bcy = H * prm.posy / 100.f, bw = W * prm.taille / 100.f, bh = H * 0.45f;
	const float rot = prm.angle * kPi / 180.f;
	const float sc  = std::min( bw / std::max( 1.f, x1 - x0 ), bh / std::max( 1.f, y1 - y0 ) );
	shape.cap       = 21.f * sc;
	shape.step      = std::max( 2.f, shape.cap * 0.025f );
	const float cr = std::cos( rot ), sr = std::sin( rot ), mx = ( x0 + x1 ) / 2, my = ( y0 + y1 ) / 2;
	const float amp = prm.tremble / 100.f * shape.cap * 0.1f, per = shape.cap * 0.9f;

	for( const RawStroke& st : S )
	{
		std::vector< Pt > q;
		q.reserve( st.o.size() );
		for( const Pt& p : st.o )
		{
			const float ax = ( p.x - mx ) * sc, ay = ( p.y - my ) * sc;
			q.push_back( { bcx + ax * cr - ay * sr, bcy + ax * sr + ay * cr } );
		}
		const std::vector< float > p = Smooth( q, shape.step );
		const int n                  = int( p.size() / 2 );
		Noise1 nz( R );
		TagStroke ts;
		ts.thin = st.thin;
		ts.gap  = st.gap;
		ts.p.resize( p.size() );
		float s = 0.f;
		for( int i = 0; i < n; ++i )
		{
			if( i )
				s += std::hypot( p[ 2 * i ] - p[ 2 * i - 2 ], p[ 2 * i + 1 ] - p[ 2 * i - 1 ] );
			const int a = std::max( 0, i - 1 ), b = std::min( n - 1, i + 1 );
			const float tx = p[ 2 * b ] - p[ 2 * a ], ty = p[ 2 * b + 1 ] - p[ 2 * a + 1 ];
			const float tl = std::max( 1e-6f, std::hypot( tx, ty ) ), d = amp * nz( s / per );
			ts.p[ 2 * i ]     = p[ 2 * i ] - ty / tl * d;
			ts.p[ 2 * i + 1 ] = p[ 2 * i + 1 ] + tx / tl * d;
		}
		shape.strokes.push_back( std::move( ts ) );
	}
	return shape;
}

Timeline MakeTimeline( const TagShape& shape )
{
	Timeline tl;
	Rng R( shape.seed ^ 0x9E3779B9u );
	Noise1 fl( R );
	const float cap = std::max( 1.f, shape.cap ), v0 = 14.f * cap;
	tl.v0           = v0;
	float t         = 0.45f;
	bool hasPrev    = false;
	float px = 0, py = 0;
	for( const TagStroke& s : shape.strokes )
	{
		const std::vector< float >& p = s.p;
		const int n                   = int( p.size() / 2 );
		if( n < 1 )
			continue;
		TimedStroke ts;
		ts.p    = p;
		ts.thin = s.thin;
		ts.ti.resize( n );
		ts.dts.resize( n );
		std::vector< float > cum( n, 0.f );
		for( int i = 1; i < n; ++i )
			cum[ i ] = cum[ i - 1 ] + std::hypot( p[ 2 * i ] - p[ 2 * i - 2 ], p[ 2 * i + 1 ] - p[ 2 * i - 1 ] );
		const bool cont = s.gap == Gap::None;
		if( hasPrev && !cont )
		{
			float gap = 0.f;
			switch( s.gap )
			{
			case Gap::Letter:
				gap = 0.03f;
				break;
			case Gap::Word:
				gap = 0.22f;
				break;
			case Gap::Line:
				gap = 0.3f;
				break;
			default:
				break;
			}
			t += 0.025f + std::hypot( p[ 0 ] - px, p[ 1 ] - py ) / ( v0 * 3.f ) + gap;
		}
		const float dwell = cont ? 0.004f : 0.02f + R.next() * 0.04f;
		const float Lt = cum[ n - 1 ], ramp = cap * 0.35f, vs = v0 * ( s.thin ? 1.6f : 1.f );
		t += dwell;
		ts.ti[ 0 ]  = t;
		ts.dts[ 0 ] = dwell;
		for( int i = 1; i < n; ++i )
		{
			const float r = std::min( 1.f, std::min( cont ? ramp : cum[ i ], Lt - cum[ i ] ) / ramp );
			float f       = 0.4f + 0.6f * r * r * ( 3.f - 2.f * r );
			const int a = std::max( 0, i - 3 ), b = std::min( n - 1, i + 3 );
			const float ux = p[ 2 * i ] - p[ 2 * a ], uy = p[ 2 * i + 1 ] - p[ 2 * a + 1 ];
			const float wx = p[ 2 * b ] - p[ 2 * i ], wy = p[ 2 * b + 1 ] - p[ 2 * i + 1 ];
			const float nu = std::hypot( ux, uy ), nw = std::hypot( wx, wy );
			const float cs = ( ux * wx + uy * wy ) / ( ( nu > 0 ? nu : 1 ) * ( nw > 0 ? nw : 1 ) );
			f /= 1.f + 1.1f * std::acos( std::clamp( cs, -1.f, 1.f ) );
			f *= 0.85f + 0.15f * ( fl( cum[ i ] / cap * 1.5f ) + 1.f );
			const float dt = ( cum[ i ] - cum[ i - 1 ] ) / ( vs * f );
			t += dt;
			ts.ti[ i ]  = t;
			ts.dts[ i ] = dt;
		}
		if( !cont )
			t += 0.01f + R.next() * 0.02f;
		px      = p[ 2 * n - 2 ];
		py      = p[ 2 * n - 1 ];
		hasPrev = true;
		tl.strokes.push_back( std::move( ts ) );
	}
	tl.total = t;
	return tl;
}

}// namespace t2g
