// Tests du cœur (Linux, ASan + UBSan) : texte, polices, mise en page, geste, simulation.
// Argument facultatif : dossier contenant union_gothic*.ttf (tests Union Gothic sautés sinon).
#include "core/engine.h"
#include "core/skeleton.h"
#include "core/tag.h"
#include "core/text.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace t2g;

static int g_fail = 0, g_pass = 0;
#define CHECK( cond )                                                                \
	do                                                                               \
	{                                                                                \
		if( cond )                                                                   \
			++g_pass;                                                                \
		else                                                                         \
		{                                                                            \
			++g_fail;                                                                \
			std::printf( "ÉCHEC %s:%d : %s\n", __FILE__, __LINE__, #cond );          \
		}                                                                            \
	} while( 0 )

static std::unique_ptr< GlyphSource > LoadUnion( const char* dir )
{
	if( !dir )
		return nullptr;
	DIR* d = opendir( dir );
	if( !d )
		return nullptr;
	std::string path;
	while( dirent* e = readdir( d ) )
	{
		const std::string n = e->d_name;
		if( ( n.rfind( "union_gothic", 0 ) == 0 || n.rfind( "UnionGothic", 0 ) == 0 ) && n.size() > 4 &&
			n.compare( n.size() - 4, 4, ".ttf" ) == 0 )
			path = std::string( dir ) + "/" + n;
	}
	closedir( d );
	if( path.empty() )
		return nullptr;
	std::ifstream f( path, std::ios::binary );
	std::vector< unsigned char > data( ( std::istreambuf_iterator< char >( f ) ), std::istreambuf_iterator< char >() );
	std::string err;
	auto font = MakeSkeletonFont( std::move( data ), err );
	if( !font )
		std::printf( "Union Gothic illisible : %s\n", err.c_str() );
	return font;
}

static void TestText()
{
	CHECK( NormalizeText( "  Collecti'FROG  " ) == U"Collecti'FROG" );
	CHECK( NormalizeText( "l\xE2\x80\x99" "artiste" ) == U"l'artiste" );            // apostrophe typographique
	CHECK( NormalizeText( "a \xE2\x80\x94 b" ) == U"a - b" );                       // tiret cadratin
	CHECK( NormalizeText( "M\xC3\xA9lodie" ) == U"Mélodie" );                  // UTF-8
	CHECK( NormalizeText( "M\xE9lodie" ) == U"Mélodie" );                      // Latin-1
	CHECK( NormalizeText( "a\t\n  b" ) == U"a b" );
	CHECK( NormalizeText( std::string( 100, 'x' ) ).size() == kMaxChars );
	CHECK( NormalizeText( "" ).empty() );
	CHECK( ToUtf8( U"été" ) == "\xC3\xA9t\xC3\xA9" );
}

static void TestFont( GlyphSource& f, const char* name )
{
	int missing = 0;
	for( char32_t c : std::u32string( U"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789'&-!?." ) )
	{
		const Glyph* g = f.GetGlyph( c );
		if( !g || g->st.empty() )
		{
			++missing;
			std::printf( "  %s : glyphe vide U+%04X\n", name, unsigned( c ) );
		}
	}
	CHECK( missing == 0 );
	int accents = 0;
	for( char32_t c : std::u32string( U"éèêàçôïÉ" ) )
		accents += f.GetGlyph( c ) && !f.GetGlyph( c )->st.empty();
	std::printf( "  %s : %d/8 accents\n", name, accents );
	CHECK( f.GetGlyph( U'中' ) == nullptr || f.GetGlyph( U'中' )->st.empty() );
	// « O » doit avoir une boucle fermée (1 trait), « H » trois traits.
	const Glyph* o = f.GetGlyph( U'O' );
	CHECK( o && o->st.size() >= 1 );
	const Glyph* h = f.GetGlyph( U'H' );
	CHECK( h && h->st.size() == 3 );
	if( h )
		std::printf( "  %s : H = %zu traits, O = %zu trait(s)\n", name, h->st.size(), o ? o->st.size() : 0 );
}

static void TestShape( GlyphSource& f, const char* name )
{
	const int W = 1920, H = 1080;
	for( int st = 0; st < 2; ++st )
		for( int ul = 0; ul < 2; ++ul )
		{
			Params p;
			p.style    = Style( st );
			p.souligne = ul;
			p.texte    = "Collecti'FROG";
			TagShape s = BuildTag( NormalizeText( p.texte ), p, f, W, H );
			CHECK( !s.strokes.empty() );
			float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
			for( const TagStroke& t : s.strokes )
				for( size_t i = 0; i + 1 < t.p.size(); i += 2 )
				{
					x0 = std::fmin( x0, t.p[ i ] );
					x1 = std::fmax( x1, t.p[ i ] );
					y0 = std::fmin( y0, t.p[ i + 1 ] );
					y1 = std::fmax( y1, t.p[ i + 1 ] );
				}
			const float margin = s.cap * 0.3f;// tremble
			CHECK( x1 - x0 <= W * p.taille / 100.f + 2 * margin );
			CHECK( y1 - y0 <= H * 0.45f + 2 * margin );
			CHECK( std::fabs( ( x0 + x1 ) / 2 - W * 0.5f ) < margin + 2 );
			Timeline tl = MakeTimeline( s );
			std::printf( "  %s style %d souligne %d : %zu traits, cap %.0f px, %.1f s à 1x\n", name, st, ul, s.strokes.size(), s.cap,
						 tl.total / kTempo );
		}
	// Déterminisme et variante.
	Params p;
	TagShape a = BuildTag( U"ABCDEFGH", p, f, W, H ), b = BuildTag( U"ABCDEFGH", p, f, W, H );
	CHECK( a.strokes.size() == b.strokes.size() && a.strokes[ 0 ].p == b.strokes[ 0 ].p );
	p.variante = 7;
	TagShape c = BuildTag( U"ABCDEFGH", p, f, W, H );
	CHECK( c.strokes[ 0 ].p != a.strokes[ 0 ].p );
	// Rythme : 8 lettres en 10 à 20 s à 1×.
	for( const char32_t* word : { U"ABCDEFGH", U"Marcello", U"KOMPRESS" } )
	{
		Params q;
		const float sec = MakeTimeline( BuildTag( word, q, f, W, H ) ).total / kTempo;
		std::printf( "  %s : 8 lettres « %s » : %.1f s à 1x\n", name, ToUtf8( word ).c_str(), sec );
		CHECK( sec > 10.f && sec < 20.f );
	}
}

static std::vector< Dab > RunFor( Engine& e, int frames, bool& sawClear )
{
	std::vector< Dab > all, out;
	for( int i = 0; i < frames; ++i )
	{
		out.clear();
		bool clear = false;
		e.Advance( 1.0 / 60.0, out, clear );
		if( clear )
		{
			sawClear = true;
			all.clear();
		}
		all.insert( all.end(), out.begin(), out.end() );
	}
	return all;
}

// Avance de « sec » secondes par images de 1/60 s ; « clear » vaut vrai si une image a vidé le mur.
static void Feed( Engine& e, double sec, std::vector< Dab >& out, bool& clear )
{
	clear = false;
	for( int i = 0; i < int( sec * 60 ); ++i )
	{
		bool c = false;
		e.Advance( 1.0 / 60.0, out, c );
		clear = clear || c;
	}
}

static bool SameDabs( const std::vector< Dab >& a, const std::vector< Dab >& b )
{
	if( a.size() != b.size() )
		return false;
	for( size_t i = 0; i < a.size(); ++i )
		if( a[ i ].x != b[ i ].x || a[ i ].y != b[ i ].y || a[ i ].size != b[ i ].size || a[ i ].alpha != b[ i ].alpha ||
			a[ i ].kind != b[ i ].kind )
			return false;
	return true;
}

static void TestEngine( GlyphSource* indus, GlyphSource* uni )
{
	Params p;
	Engine e;
	e.SetFonts( indus, uni );
	e.SetViewport( 1920, 1080 );
	e.SetParams( p );
	bool cleared = false;
	std::vector< Dab > ref = RunFor( e, 60 * 5, cleared );
	CHECK( cleared );// le premier tag vide le mur
	CHECK( !ref.empty() );
	const EngineStats s = e.Stats();
	CHECK( s.hasTag && s.active && s.progress > 0.f && s.progress < 1.f );
	std::printf( "  moteur : %zu dabs en 5 s, progression %.0f %%, durée %.1f s\n", ref.size(), s.progress * 100.f, s.duration );

	// Re-rendu après un réglage de forme : rejoue exactement la même peinture.
	Engine f;
	f.SetFonts( indus, uni );
	f.SetViewport( 1920, 1080 );
	f.SetParams( p );
	bool c2 = false;
	RunFor( f, 60 * 5, c2 );
	Params q   = p;
	q.posx     = 30.f;
	f.SetParams( q );
	f.SetParams( p );// retour au réglage initial : la forme est la même, le re-rendu doit coïncider
	std::vector< Dab > out;
	bool clear = false;
	f.Advance( 0.0, out, clear );
	CHECK( clear );
	CHECK( SameDabs( ref, out ) );

	// Vitesse 4× : le tag finit, puis plus rien ne bouge une fois les coulures sèches.
	Engine g;
	g.SetFonts( indus, uni );
	g.SetViewport( 1920, 1080 );
	p.vitesse = 4.f;
	g.SetParams( p );
	bool c3 = false;
	RunFor( g, 60 * 30, c3 );
	CHECK( g.Stats().progress >= 1.f );
	CHECK( !g.Stats().active );
	out.clear();
	g.Advance( 1.0, out, clear );
	CHECK( out.empty() );

	// Effacer : vide, puis plus aucun dab.
	g.Effacer();
	out.clear();
	g.Advance( 1.0 / 60, out, clear );
	CHECK( clear && out.empty() && !g.Stats().hasTag );
	// Nouveau texte : repart.
	p.texte = "Nouveau";
	g.SetParams( p );
	out.clear();
	Feed( g, 3.0, out, clear );
	CHECK( clear && !out.empty() );

	// Texte vide : pas de tag, pas de plantage.
	p.texte = "   ";
	g.SetParams( p );
	out.clear();
	g.Advance( 1.0, out, clear );
	CHECK( out.empty() && !g.Stats().hasTag );

	// Union Gothic demandée sans le fichier : repli sur Industrielle avec message.
	Engine u;
	u.SetFonts( indus, nullptr );
	Params pu;
	pu.police = FontChoice::UnionGothic;
	u.SetParams( pu );
	out.clear();
	Feed( u, 3.0, out, clear );
	CHECK( !out.empty() );
	CHECK( !u.TakeMessages().empty() );

	// Caractère absent : remplacé, signalé une fois.
	Engine m;
	m.SetFonts( indus, uni );
	Params pm;
	pm.texte = "A\xE4\xB8\xAD" "B";
	m.SetParams( pm );
	out.clear();
	m.Advance( 1.0, out, clear );
	CHECK( m.TakeMessages().size() == 1 );
}

static void TestSkeleton()
{
	// Un anneau épais doit donner une seule boucle fermée.
	const int W = 80, H = 80;
	std::vector< uint8_t > cov( W * H, 0 );
	for( int y = 0; y < H; ++y )
		for( int x = 0; x < W; ++x )
		{
			const float r = std::hypot( x - 40.f, y - 40.f );
			cov[ y * W + x ] = ( r > 20 && r < 30 ) ? 255 : 0;
		}
	auto paths = SkeletonizeCoverage( cov.data(), W, H, W, 3 );
	CHECK( paths.size() == 1 );
	if( !paths.empty() )
	{
		const PtF a = paths[ 0 ].front(), b = paths[ 0 ].back();
		CHECK( std::hypot( a.x - b.x, a.y - b.y ) < 3.f );
		CHECK( paths[ 0 ].size() >= 8 );
	}
}

int main( int argc, char** argv )
{
	std::printf( "Texte\n" );
	TestText();
	std::printf( "Squelette\n" );
	TestSkeleton();
	auto relief = MakeReliefFont();
	std::printf( "Industrielle\n" );
	TestFont( *relief, "Industrielle" );
	TestShape( *relief, "Industrielle" );
	auto uni = LoadUnion( argc > 1 ? argv[ 1 ] : nullptr );
	if( uni )
	{
		std::printf( "Union Gothic\n" );
		for( float w : { 50.f, 85.f, 200.f } )
		{
			uni->SetWidth( w );
			TestFont( *uni, "Union Gothic" );
		}
		TestShape( *uni, "Union Gothic" );
	}
	else
		std::printf( "Union Gothic : fichier absent, tests sautés\n" );
	std::printf( "Moteur\n" );
	TestEngine( relief.get(), uni.get() );
	std::printf( "\n%d vérifications, %d échec(s)\n", g_pass + g_fail, g_fail );
	return g_fail ? 1 : 0;
}
