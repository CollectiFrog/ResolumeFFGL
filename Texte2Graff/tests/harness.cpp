// Banc de rendu hors écran (Linux, EGL sans surface, Mesa llvmpipe) : joue le plugin comme Arena
// (moteur + rendu OpenGL 4.1, 60 i/s) et enregistre des PNG de contrôle à 960×540.
//   t2g_harness <dossier de sortie> [dossier de polices]
#include "render/renderer.h"

#include <EGL/egl.h>
#include <EGL/eglext.h>

#include <cmath>
#include <cstdio>
#include <dirent.h>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

bool WritePng( const std::string& path, int w, int h, const std::vector< uint8_t >& rgb );

using namespace t2g;

namespace
{
const int W = 1920, H = 1080;

bool MakeContext()
{
	auto getPlatformDisplay = reinterpret_cast< PFNEGLGETPLATFORMDISPLAYEXTPROC >( eglGetProcAddress( "eglGetPlatformDisplayEXT" ) );
	EGLDisplay dpy          = getPlatformDisplay ? getPlatformDisplay( EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr )
												 : eglGetDisplay( EGL_DEFAULT_DISPLAY );
	if( dpy == EGL_NO_DISPLAY || !eglInitialize( dpy, nullptr, nullptr ) )
	{
		std::printf( "EGL : pas d'affichage (0x%x)\n", eglGetError() );
		return false;
	}
	eglBindAPI( EGL_OPENGL_API );
	// Sans surface : ne pas exiger EGL_WINDOW_BIT (valeur par défaut d'EGL_SURFACE_TYPE).
	const EGLint cfgAttr[] = { EGL_SURFACE_TYPE, 0, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_NONE };
	EGLConfig cfg;
	EGLint n = 0;
	if( !eglChooseConfig( dpy, cfgAttr, &cfg, 1, &n ) || n < 1 )
	{
		std::printf( "EGL : aucune config (0x%x)\n", eglGetError() );
		return false;
	}
	const EGLint ctxAttr[] = { EGL_CONTEXT_MAJOR_VERSION, 4, EGL_CONTEXT_MINOR_VERSION, 1, EGL_CONTEXT_OPENGL_PROFILE_MASK,
							   EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE };
	EGLContext ctx         = eglCreateContext( dpy, cfg, EGL_NO_CONTEXT, ctxAttr );
	if( ctx == EGL_NO_CONTEXT || !eglMakeCurrent( dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx ) )
	{
		std::printf( "EGL : pas de contexte 4.1 core (0x%x)\n", eglGetError() );
		return false;
	}
	glewExperimental = GL_TRUE;
	glewInit();// avec GLEW_EGL, une erreur sur la partie EGL est sans conséquence ici
	while( glGetError() != GL_NO_ERROR )
	{
	}
	return glCreateShader != nullptr;
}

std::unique_ptr< GlyphSource > LoadUnion( const char* dir )
{
	DIR* d = dir ? opendir( dir ) : nullptr;
	if( !d )
		return nullptr;
	std::string path;
	while( dirent* e = readdir( d ) )
	{
		const std::string nm = e->d_name;
		if( nm.rfind( "union_gothic", 0 ) == 0 && nm.size() > 4 && nm.compare( nm.size() - 4, 4, ".ttf" ) == 0 )
			path = std::string( dir ) + "/" + nm;
	}
	closedir( d );
	if( path.empty() )
		return nullptr;
	std::ifstream f( path, std::ios::binary );
	std::vector< unsigned char > data( ( std::istreambuf_iterator< char >( f ) ), std::istreambuf_iterator< char >() );
	std::string err;
	return MakeSkeletonFont( std::move( data ), err );
}

// FBO de sortie, comme celui d'Arena.
struct Target
{
	GLuint fbo = 0, tex = 0;
	Target()
	{
		glGenTextures( 1, &tex );
		glBindTexture( GL_TEXTURE_2D, tex );
		glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr );
		glGenFramebuffers( 1, &fbo );
		glBindFramebuffer( GL_FRAMEBUFFER, fbo );
		glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0 );
		glBindFramebuffer( GL_FRAMEBUFFER, 0 );
	}
	// Pose la sortie (prémultipliée) sur un mur sombre, réduit de moitié, et l'enregistre.
	void Save( const std::string& path )
	{
		std::vector< uint8_t > px( size_t( W ) * H * 4 );
		glBindFramebuffer( GL_FRAMEBUFFER, fbo );
		glReadPixels( 0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px.data() );
		glBindFramebuffer( GL_FRAMEBUFFER, 0 );
		const int w = W / 2, h = H / 2;
		std::vector< uint8_t > rgb( size_t( w ) * h * 3 );
		const float bg[ 3 ] = { 24.f, 23.f, 22.f };
		for( int y = 0; y < h; ++y )
			for( int x = 0; x < w; ++x )
				for( int c = 0; c < 3; ++c )
				{
					float acc = 0.f;
					for( int k = 0; k < 4; ++k )
					{
						const int sx = 2 * x + ( k & 1 ), sy = H - 1 - ( 2 * y + ( k >> 1 ) );// GL : bas à gauche
						const uint8_t* p = &px[ ( size_t( sy ) * W + sx ) * 4 ];
						acc += p[ c ] + bg[ c ] * ( 1.f - p[ 3 ] / 255.f );
					}
					rgb[ ( size_t( y ) * w + x ) * 3 + c ] = uint8_t( std::fmin( 255.f, acc / 4.f + 0.5f ) );
				}
		WritePng( path, w, h, rgb );
	}
};

struct Scenario
{
	std::string name;
	Params p;
	std::vector< float > shots;// secondes
	bool needsUnion = false;
};

void Run( const Scenario& s, GlyphSource* indus, GlyphSource* uni, Renderer& r, Target& t, const std::string& outDir )
{
	Engine e;
	e.SetFonts( indus, uni );
	e.SetViewport( W, H );
	e.SetParams( s.p );
	r.Resize( W, H );
	r.Clear();
	const float rgba[ 4 ] = { 0.953f, 0.941f, 0.910f, 1.f };
	std::vector< Dab > dabs;
	int frame = 0;
	size_t shot = 0;
	float doneAt = -1.f;
	while( shot < s.shots.size() )
	{
		dabs.clear();
		bool clear = false;
		e.Advance( 1.0 / 60.0, dabs, clear );
		if( clear )
			r.Clear();
		r.Paint( dabs );
		++frame;
		const float now = frame / 60.f;
		const EngineStats st = e.Stats();
		if( doneAt < 0.f && st.progress >= 1.f )
			doneAt = now;
		if( now >= s.shots[ shot ] - 1e-4f )
		{
			r.Composite( t.fbo, 0, 0, W, H, rgba, true );
			char nm[ 256 ];
			std::snprintf( nm, sizeof( nm ), "%s/%s_%04.1fs.png", outDir.c_str(), s.name.c_str(), s.shots[ shot ] );
			t.Save( nm );
			std::printf( "  %s  (progression %3.0f %%, %zu dabs)\n", nm, st.progress * 100.f, st.dabsTotal );
			++shot;
		}
	}
	std::printf( "  %s : tracé fini à %.1f s (durée annoncée %.1f s)\n", s.name.c_str(), doneAt, e.Stats().duration );
	for( const std::string& m : e.TakeMessages() )
		std::printf( "  log : %s\n", m.c_str() );
}
}// namespace

int main( int argc, char** argv )
{
	const std::string outDir = argc > 1 ? argv[ 1 ] : ".";
	if( !MakeContext() )
	{
		std::printf( "Pas de contexte OpenGL 4.1 (EGL)\n" );
		return 1;
	}
	std::printf( "GL : %s / %s\n", glGetString( GL_VERSION ), glGetString( GL_RENDERER ) );
	auto indus = MakeReliefFont();
	auto uni   = LoadUnion( argc > 2 ? argv[ 2 ] : nullptr );
	std::printf( "Union Gothic : %s\n", uni ? "chargée" : "absente" );

	Renderer r;
	std::string err;
	if( !r.Init( err ) )
	{
		std::printf( "Renderer : %s\n", err.c_str() );
		return 1;
	}
	Target t;

	std::vector< Scenario > sc;
	Params p;
	sc.push_back( { "indus_lisible", p, { 2.f, 6.f, 12.f, 22.f } } );
	p.style    = Style::Artistique;
	p.souligne = true;
	sc.push_back( { "indus_artistique", p, { 22.f } } );
	p          = Params{};
	p.texte    = "Techno Cambrousse";
	p.vitesse  = 4.f;
	p.angle    = -8.f;
	sc.push_back( { "indus_2lignes_4x", p, { 8.f } } );
	p          = Params{};
	p.police   = FontChoice::UnionGothic;
	p.vitesse  = 2.f;
	sc.push_back( { "union_lisible", p, { 12.f }, true } );
	p.style    = Style::Artistique;
	p.souligne = true;
	p.largeur  = 60.f;
	sc.push_back( { "union_artistique", p, { 12.f }, true } );
	p          = Params{};
	p.texte    = "DJ M\xC3\xA9lodie & K\xC3\xA9lia !";
	p.vitesse  = 4.f;
	p.taille   = 50.f;
	p.posx     = 35.f;
	p.posy     = 30.f;
	sc.push_back( { "accents", p, { 8.f } } );

	for( const Scenario& s : sc )
	{
		if( s.needsUnion && !uni )
			continue;
		std::printf( "%s\n", s.name.c_str() );
		Run( s, indus.get(), uni.get(), r, t, outDir );
	}
	r.Release();
	return 0;
}
