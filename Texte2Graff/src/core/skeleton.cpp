#include "skeleton.h"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace t2g
{
namespace
{
const int DX[ 8 ] = { 1, 1, 0, -1, -1, -1, 0, 1 };
const int DY[ 8 ] = { 0, 1, 1, 1, 0, -1, -1, -1 };

// Voisins en m-adjacence : un voisin diagonal est ignoré si un voisin orthogonal le relie déjà.
// Les escaliers du squelette gardent ainsi un degré 2.
void Neighbours( const std::vector< uint8_t >& B, int w, int i, std::vector< int >& r )
{
	r.clear();
	const int x = i % w, y = i / w;
	for( int k = 0; k < 8; ++k )
	{
		const int j = ( y + DY[ k ] ) * w + x + DX[ k ];
		if( !B[ j ] )
			continue;
		if( k & 1 )
		{
			const int a = ( y + DY[ k - 1 ] ) * w + x + DX[ k - 1 ];
			const int b = ( y + DY[ ( k + 1 ) & 7 ] ) * w + x + DX[ ( k + 1 ) & 7 ];
			if( B[ a ] || B[ b ] )
				continue;
		}
		r.push_back( j );
	}
}

struct Path
{
	Polyline pts;
	int a = -1, b = -1;// nœuds d'extrémité (-1 : aucun)
	bool closed = false, dot = false;
};

float Length( const Path& p )
{
	float s = 0.f;
	for( size_t k = 1; k < p.pts.size(); ++k )
		s += std::hypot( p.pts[ k ].x - p.pts[ k - 1 ].x, p.pts[ k ].y - p.pts[ k - 1 ].y );
	return s;
}

}// namespace

void Thin( std::vector< uint8_t >& B, int w, int h )
{
	std::vector< int > del;
	bool changed = true;
	while( changed )
	{
		changed = false;
		for( int pass = 0; pass < 2; ++pass )
		{
			del.clear();
			for( int y = 1; y < h - 1; ++y )
				for( int x = 1; x < w - 1; ++x )
				{
					const int i = y * w + x;
					if( !B[ i ] )
						continue;
					const int p2 = B[ i - w ], p3 = B[ i - w + 1 ], p4 = B[ i + 1 ], p5 = B[ i + w + 1 ];
					const int p6 = B[ i + w ], p7 = B[ i + w - 1 ], p8 = B[ i - 1 ], p9 = B[ i - w - 1 ];
					const int b = p2 + p3 + p4 + p5 + p6 + p7 + p8 + p9;
					if( b < 2 || b > 6 )
						continue;
					const int a = ( !p2 && p3 ) + ( !p3 && p4 ) + ( !p4 && p5 ) + ( !p5 && p6 ) + ( !p6 && p7 ) + ( !p7 && p8 ) +
								  ( !p8 && p9 ) + ( !p9 && p2 );
					if( a != 1 )
						continue;
					if( pass == 0 ? ( ( p2 && p4 && p6 ) || ( p4 && p6 && p8 ) ) : ( ( p2 && p4 && p8 ) || ( p2 && p6 && p8 ) ) )
						continue;
					del.push_back( i );
				}
			if( !del.empty() )
			{
				changed = true;
				for( int i : del )
					B[ i ] = 0;
			}
		}
	}
}

std::vector< Polyline > SkeletonPaths( const std::vector< uint8_t >& B, int w, int h, float sw )
{
	std::vector< int > pix;
	for( int i = 0; i < w * h; ++i )
		if( B[ i ] )
			pix.push_back( i );
	std::unordered_map< int, std::vector< int > > N;
	std::vector< int > tmp;
	for( int i : pix )
	{
		Neighbours( B, w, i, tmp );
		N[ i ] = tmp;
	}
	auto deg    = [ & ]( int i ) { return int( N[ i ].size() ); };
	auto isNode = [ & ]( int i ) { return deg( i ) != 2; };
	auto XY     = [ & ]( int i ) { return PtF{ float( i % w ) + 0.5f, float( i / w ) + 0.5f }; };

	// Nœuds : pixels de degré différent de 2 ; des pixels-nœuds voisins forment un seul nœud.
	struct Cluster
	{
		float x, y;
		bool junc, used;
	};
	std::vector< Cluster > C;
	std::unordered_map< int, int > cl;
	for( int i : pix )
	{
		if( !isNode( i ) || cl.count( i ) )
			continue;
		const int id = int( C.size() );
		std::vector< int > stack{ i }, mem;
		cl[ i ] = id;
		while( !stack.empty() )
		{
			const int a = stack.back();
			stack.pop_back();
			mem.push_back( a );
			const int ax = a % w, ay = a / w;
			for( int k = 0; k < 8; ++k )
			{
				const int j = ( ay + DY[ k ] ) * w + ax + DX[ k ];
				if( B[ j ] && isNode( j ) && !cl.count( j ) )
				{
					cl[ j ] = id;
					stack.push_back( j );
				}
			}
		}
		float sx = 0, sy = 0;
		bool junc = false;
		for( int a : mem )
		{
			const PtF p = XY( a );
			sx += p.x;
			sy += p.y;
			if( deg( a ) >= 3 )
				junc = true;
		}
		C.push_back( { sx / mem.size(), sy / mem.size(), junc, false } );
	}

	std::vector< uint8_t > vis( size_t( w ) * h, 0 );
	std::vector< Path > paths;
	for( int i : pix )
	{
		if( !isNode( i ) )
			continue;
		const int ci = cl[ i ];
		for( int j : N[ i ] )
		{
			if( isNode( j ) || vis[ j ] )
				continue;
			Path p;
			p.pts.push_back( { C[ ci ].x, C[ ci ].y } );
			int prev = i, cur = j, end = -1;
			for( ;; )
			{
				if( isNode( cur ) )
				{
					end = cl[ cur ];
					break;
				}
				vis[ cur ] = 1;
				p.pts.push_back( XY( cur ) );
				int nx = -1;
				for( int k : N[ cur ] )
					if( k != prev && ( isNode( k ) || !vis[ k ] ) )
					{
						nx = k;
						break;
					}
				if( nx < 0 )
					break;
				prev = cur;
				cur  = nx;
			}
			if( end >= 0 )
			{
				p.pts.push_back( { C[ end ].x, C[ end ].y } );
				C[ end ].used = true;
			}
			C[ ci ].used = true;
			p.a          = ci;
			p.b          = end;
			paths.push_back( std::move( p ) );
		}
	}
	// Boucles fermées sans aucun nœud (o, 0).
	for( int i : pix )
	{
		if( isNode( i ) || vis[ i ] )
			continue;
		Path p;
		p.closed = true;
		int prev = -1, cur = i;
		for( ;; )
		{
			vis[ cur ] = 1;
			p.pts.push_back( XY( cur ) );
			int nx = -1;
			for( int k : N[ cur ] )
				if( k != prev && !vis[ k ] )
				{
					nx = k;
					break;
				}
			if( nx < 0 )
				break;
			prev = cur;
			cur  = nx;
		}
		p.pts.push_back( p.pts.front() );
		paths.push_back( std::move( p ) );
	}
	for( size_t id = 0; id < C.size(); ++id )
		if( !C[ id ].used )
		{
			Path p;
			p.dot = true;
			p.a = p.b = int( id );
			p.pts.push_back( { C[ id ].x, C[ id ].y } );
			paths.push_back( std::move( p ) );
		}

	// Ergots : branches courtes entre une jonction et une pointe.
	auto isEnd = [ & ]( int c ) { return c >= 0 && !C[ c ].junc; };
	auto isJ   = [ & ]( int c ) { return c >= 0 && C[ c ].junc; };
	paths.erase( std::remove_if( paths.begin(), paths.end(),
								 [ & ]( const Path& p ) {
									 return !p.dot && !p.closed && Length( p ) < sw * 0.9f &&
											( ( isEnd( p.a ) && isJ( p.b ) ) || ( isEnd( p.b ) && isJ( p.a ) ) );
								 } ),
				 paths.end() );

	// Fusion aux jonctions : on prolonge le trait le plus droit.
	auto dirAt = [ & ]( const Path& p, bool atStart ) {
		const int n = int( p.pts.size() );
		const int k = std::min( n - 1, std::max( 2, int( std::lround( sw * 1.2f ) ) ) );
		const PtF a = atStart ? p.pts[ 0 ] : p.pts[ n - 1 ];
		const PtF b = atStart ? p.pts[ k ] : p.pts[ n - 1 - k ];
		return PtF{ b.x - a.x, b.y - a.y };
	};
	for( int guard = 0; guard < 200; ++guard )
	{
		struct End
		{
			int pi;
			bool s;
		};
		std::unordered_map< int, std::vector< End > > ends;
		for( int pi = 0; pi < int( paths.size() ); ++pi )
		{
			const Path& p = paths[ pi ];
			if( p.dot || p.closed || p.a == p.b )
				continue;
			if( p.a >= 0 )
				ends[ p.a ].push_back( { pi, true } );
			if( p.b >= 0 )
				ends[ p.b ].push_back( { pi, false } );
		}
		float bc = 2.f;
		End best0{ -1, false }, best1{ -1, false };
		for( auto& kv : ends )
		{
			const auto& L = kv.second;
			if( L.size() < 2 )
				continue;
			const float lim = L.size() == 2 ? 1.01f : -0.5f;
			for( size_t x = 0; x < L.size(); ++x )
				for( size_t y = x + 1; y < L.size(); ++y )
				{
					if( L[ x ].pi == L[ y ].pi )
						continue;
					const PtF u = dirAt( paths[ L[ x ].pi ], L[ x ].s ), v = dirAt( paths[ L[ y ].pi ], L[ y ].s );
					const float nu = std::hypot( u.x, u.y ), nv = std::hypot( v.x, v.y );
					const float c = ( u.x * v.x + u.y * v.y ) / ( ( nu > 0 ? nu : 1 ) * ( nv > 0 ? nv : 1 ) );
					if( c < lim && c < bc )
					{
						bc    = c;
						best0 = L[ x ];
						best1 = L[ y ];
					}
				}
		}
		if( best0.pi < 0 )
			break;
		const Path& pa = paths[ best0.pi ];
		const Path& pb = paths[ best1.pi ];
		Polyline A = pa.pts, Bp = pb.pts;
		if( best0.s )
			std::reverse( A.begin(), A.end() );
		if( !best1.s )
			std::reverse( Bp.begin(), Bp.end() );
		Path m;
		m.a = best0.s ? pa.b : pa.a;
		m.b = best1.s ? pb.b : pb.a;
		m.pts = std::move( A );
		m.pts.insert( m.pts.end(), Bp.begin() + 1, Bp.end() );
		const int i0 = std::max( best0.pi, best1.pi ), i1 = std::min( best0.pi, best1.pi );
		paths.erase( paths.begin() + i0 );
		paths.erase( paths.begin() + i1 );
		paths.push_back( std::move( m ) );
	}

	std::vector< Polyline > out;
	for( Path& p : paths )
		if( p.dot || Length( p ) >= 2.f )
			out.push_back( std::move( p.pts ) );
	(void)h;
	return out;
}

Polyline Rdp( const Polyline& pts, float eps )
{
	if( pts.size() < 3 )
		return pts;
	const PtF a = pts.front(), b = pts.back();
	const float L = std::hypot( b.x - a.x, b.y - a.y );
	size_t mi     = 0;
	float md      = 0.f;
	for( size_t i = 1; i + 1 < pts.size(); ++i )
	{
		const float d = L < 1e-6f ? std::hypot( pts[ i ].x - a.x, pts[ i ].y - a.y )
								  : std::fabs( ( b.x - a.x ) * ( a.y - pts[ i ].y ) - ( a.x - pts[ i ].x ) * ( b.y - a.y ) ) / L;
		if( d > md )
		{
			md = d;
			mi = i;
		}
	}
	if( md <= eps )
		return { a, b };
	Polyline l = Rdp( Polyline( pts.begin(), pts.begin() + mi + 1 ), eps );
	Polyline r = Rdp( Polyline( pts.begin() + mi, pts.end() ), eps );
	l.pop_back();
	l.insert( l.end(), r.begin(), r.end() );
	return l;
}

std::vector< Polyline > SkeletonizeCoverage( const uint8_t* cov, int w, int h, int pitch, int pad )
{
	const int W = w + 2 * pad, H = h + 2 * pad;
	std::vector< uint8_t > B( size_t( W ) * H, 0 );
	int area = 0;
	for( int y = 0; y < h; ++y )
		for( int x = 0; x < w; ++x )
			if( cov[ y * pitch + x ] > 127 )
			{
				B[ ( y + pad ) * W + x + pad ] = 1;
				++area;
			}
	if( !area )
		return {};
	Thin( B, W, H );
	int sk = 0;
	for( uint8_t v : B )
		sk += v;
	const float sw = float( area ) / float( std::max( 1, sk ) );
	std::vector< Polyline > paths = SkeletonPaths( B, W, H, sw );
	for( Polyline& p : paths )
	{
		p = Rdp( p, 0.7f );
		for( PtF& q : p )
		{
			q.x -= pad;
			q.y -= pad;
		}
	}
	return paths;
}

}// namespace t2g
