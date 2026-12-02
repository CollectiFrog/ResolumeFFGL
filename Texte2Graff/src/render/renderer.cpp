#include "renderer.h"

#include <algorithm>

namespace t2g
{
namespace
{
const char* kDabVS = R"(#version 410 core
layout( location = 0 ) in vec2 corner;
layout( location = 1 ) in vec4 dab;// x, y, taille, alpha
layout( location = 2 ) in float kind;
uniform vec2 uSize;
out vec2 vOff;
out float vHalf;
out float vAlpha;
flat out int vKind;
void main()
{
	float half = max( dab.z * 0.5, 0.05 );
	float ext  = half + 1.0;// marge pour l'antialiasing
	vOff       = corner * ext;
	vHalf      = half;
	vAlpha     = dab.w;
	vKind      = int( kind + 0.5 );
	vec2 p     = dab.xy + vOff;
	gl_Position = vec4( p.x / uSize.x * 2.0 - 1.0, 1.0 - p.y / uSize.y * 2.0, 0.0, 1.0 );
}
)";

const char* kDabFS = R"(#version 410 core
in vec2 vOff;
in float vHalf;
in float vAlpha;
flat in int vKind;
out vec4 fragColor;
void main()
{
	float c;
	if( vKind == 0 )
	{
		// Dégradé radial de la maquette : 0 → 1, 0,55 → 0,95, 0,75 → 0,4, 1 → 0.
		float r = length( vOff ) / vHalf;
		if( r < 0.55 )
			c = mix( 1.0, 0.95, r / 0.55 );
		else if( r < 0.75 )
			c = mix( 0.95, 0.4, ( r - 0.55 ) / 0.2 );
		else
			c = mix( 0.4, 0.0, clamp( ( r - 0.75 ) / 0.25, 0.0, 1.0 ) );
	}
	else if( vKind == 1 )
	{
		// Carré : aire de recouvrement exacte avec le pixel (petites gouttelettes nettes).
		float m  = min( 1.0, 2.0 * vHalf );
		float cx = clamp( vHalf + 0.5 - abs( vOff.x ), 0.0, m );
		float cy = clamp( vHalf + 0.5 - abs( vOff.y ), 0.0, m );
		c        = cx * cy;
	}
	else
	{
		c = clamp( vHalf + 0.5 - length( vOff ), 0.0, min( 1.0, 2.0 * vHalf ) );
	}
	float a   = c * vAlpha;
	fragColor = vec4( a, a, a, a );
}
)";

const char* kCompVS = R"(#version 410 core
out vec2 vUV;
void main()
{
	vec2 p      = vec2( ( gl_VertexID << 1 ) & 2, gl_VertexID & 2 );
	vUV         = p;
	gl_Position = vec4( p * 2.0 - 1.0, 0.0, 1.0 );
}
)";

const char* kCompFS = R"(#version 410 core
in vec2 vUV;
uniform sampler2D uCov;
uniform vec4 uColor;
uniform int uPremul;
out vec4 fragColor;
void main()
{
	float a = clamp( texture( uCov, vUV ).r, 0.0, 1.0 ) * uColor.a;
	fragColor = uPremul != 0 ? vec4( uColor.rgb * a, a ) : vec4( uColor.rgb, a );
}
)";

GLuint Compile( GLenum type, const char* src, std::string& error )
{
	GLuint s = glCreateShader( type );
	glShaderSource( s, 1, &src, nullptr );
	glCompileShader( s );
	GLint ok = 0;
	glGetShaderiv( s, GL_COMPILE_STATUS, &ok );
	if( !ok )
	{
		char log[ 1024 ] = {};
		glGetShaderInfoLog( s, sizeof( log ), nullptr, log );
		error = std::string( "shader : " ) + log;
		glDeleteShader( s );
		return 0;
	}
	return s;
}

GLuint Link( const char* vs, const char* fs, std::string& error )
{
	GLuint v = Compile( GL_VERTEX_SHADER, vs, error );
	if( !v )
		return 0;
	GLuint f = Compile( GL_FRAGMENT_SHADER, fs, error );
	if( !f )
	{
		glDeleteShader( v );
		return 0;
	}
	GLuint p = glCreateProgram();
	glAttachShader( p, v );
	glAttachShader( p, f );
	glLinkProgram( p );
	glDeleteShader( v );
	glDeleteShader( f );
	GLint ok = 0;
	glGetProgramiv( p, GL_LINK_STATUS, &ok );
	if( !ok )
	{
		char log[ 1024 ] = {};
		glGetProgramInfoLog( p, sizeof( log ), nullptr, log );
		error = std::string( "programme : " ) + log;
		glDeleteProgram( p );
		return 0;
	}
	return p;
}

constexpr size_t kBatch = 16384;// dabs par envoi
}// namespace

// État GL de l'hôte, rendu tel quel à la sortie (règle FFGL : ne rien laisser derrière soi).
struct Renderer::SavedState
{
	GLint drawFbo = 0, readFbo = 0, viewport[ 4 ] = {}, program = 0, vao = 0, arrayBuf = 0, activeTex = 0, tex0 = 0;
	GLint srcRGB = 0, dstRGB = 0, srcA = 0, dstA = 0, eqRGB = 0, eqA = 0;
	GLboolean blend = GL_FALSE, depth = GL_FALSE, scissor = GL_FALSE, cull = GL_FALSE;
	SavedState()
	{
		glGetIntegerv( GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo );
		glGetIntegerv( GL_READ_FRAMEBUFFER_BINDING, &readFbo );
		glGetIntegerv( GL_VIEWPORT, viewport );
		glGetIntegerv( GL_CURRENT_PROGRAM, &program );
		glGetIntegerv( GL_VERTEX_ARRAY_BINDING, &vao );
		glGetIntegerv( GL_ARRAY_BUFFER_BINDING, &arrayBuf );
		glGetIntegerv( GL_ACTIVE_TEXTURE, &activeTex );
		glActiveTexture( GL_TEXTURE0 );
		glGetIntegerv( GL_TEXTURE_BINDING_2D, &tex0 );
		glGetIntegerv( GL_BLEND_SRC_RGB, &srcRGB );
		glGetIntegerv( GL_BLEND_DST_RGB, &dstRGB );
		glGetIntegerv( GL_BLEND_SRC_ALPHA, &srcA );
		glGetIntegerv( GL_BLEND_DST_ALPHA, &dstA );
		glGetIntegerv( GL_BLEND_EQUATION_RGB, &eqRGB );
		glGetIntegerv( GL_BLEND_EQUATION_ALPHA, &eqA );
		blend   = glIsEnabled( GL_BLEND );
		depth   = glIsEnabled( GL_DEPTH_TEST );
		scissor = glIsEnabled( GL_SCISSOR_TEST );
		cull    = glIsEnabled( GL_CULL_FACE );
		glDisable( GL_DEPTH_TEST );
		glDisable( GL_SCISSOR_TEST );
		glDisable( GL_CULL_FACE );
	}
	~SavedState()
	{
		glBindFramebuffer( GL_DRAW_FRAMEBUFFER, GLuint( drawFbo ) );
		glBindFramebuffer( GL_READ_FRAMEBUFFER, GLuint( readFbo ) );
		glViewport( viewport[ 0 ], viewport[ 1 ], viewport[ 2 ], viewport[ 3 ] );
		glUseProgram( GLuint( program ) );
		glBindVertexArray( GLuint( vao ) );
		glBindBuffer( GL_ARRAY_BUFFER, GLuint( arrayBuf ) );
		glActiveTexture( GL_TEXTURE0 );
		glBindTexture( GL_TEXTURE_2D, GLuint( tex0 ) );
		glActiveTexture( GLenum( activeTex ) );
		glBlendFuncSeparate( GLenum( srcRGB ), GLenum( dstRGB ), GLenum( srcA ), GLenum( dstA ) );
		glBlendEquationSeparate( GLenum( eqRGB ), GLenum( eqA ) );
		auto set = []( GLenum cap, GLboolean on ) { on ? glEnable( cap ) : glDisable( cap ); };
		set( GL_BLEND, blend );
		set( GL_DEPTH_TEST, depth );
		set( GL_SCISSOR_TEST, scissor );
		set( GL_CULL_FACE, cull );
	}
};

Renderer::~Renderer()
{
	// Les objets GL sont libérés par Release(), appelé avec le contexte courant (DeInitGL).
}

bool Renderer::Init( std::string& error )
{
	SavedState st;
	progDab = Link( kDabVS, kDabFS, error );
	if( !progDab )
		return false;
	progComp = Link( kCompVS, kCompFS, error );
	if( !progComp )
		return false;
	uDabSize    = glGetUniformLocation( progDab, "uSize" );
	uCompCov    = glGetUniformLocation( progComp, "uCov" );
	uCompColor  = glGetUniformLocation( progComp, "uColor" );
	uCompPremul = glGetUniformLocation( progComp, "uPremul" );

	const float corners[] = { -1.f, -1.f, 1.f, -1.f, -1.f, 1.f, 1.f, 1.f };
	glGenVertexArrays( 1, &vaoDab );
	glBindVertexArray( vaoDab );
	glGenBuffers( 1, &vboCorner );
	glBindBuffer( GL_ARRAY_BUFFER, vboCorner );
	glBufferData( GL_ARRAY_BUFFER, sizeof( corners ), corners, GL_STATIC_DRAW );
	glEnableVertexAttribArray( 0 );
	glVertexAttribPointer( 0, 2, GL_FLOAT, GL_FALSE, 0, nullptr );
	glGenBuffers( 1, &vboInst );
	glBindBuffer( GL_ARRAY_BUFFER, vboInst );
	glBufferData( GL_ARRAY_BUFFER, kBatch * 5 * sizeof( float ), nullptr, GL_STREAM_DRAW );
	glEnableVertexAttribArray( 1 );
	glVertexAttribPointer( 1, 4, GL_FLOAT, GL_FALSE, 5 * sizeof( float ), nullptr );
	glVertexAttribDivisor( 1, 1 );
	glEnableVertexAttribArray( 2 );
	glVertexAttribPointer( 2, 1, GL_FLOAT, GL_FALSE, 5 * sizeof( float ), reinterpret_cast< void* >( 4 * sizeof( float ) ) );
	glVertexAttribDivisor( 2, 1 );
	glGenVertexArrays( 1, &vaoComp );
	glBindVertexArray( 0 );

	if( glGetError() != GL_NO_ERROR )
	{
		error = "erreur OpenGL à l'initialisation";
		return false;
	}
	return true;
}

void Renderer::Release()
{
	if( tex )
		glDeleteTextures( 1, &tex );
	if( fbo )
		glDeleteFramebuffers( 1, &fbo );
	GLuint bufs[] = { vboCorner, vboInst };
	glDeleteBuffers( 2, bufs );
	GLuint vaos[] = { vaoDab, vaoComp };
	glDeleteVertexArrays( 2, vaos );
	if( progDab )
		glDeleteProgram( progDab );
	if( progComp )
		glDeleteProgram( progComp );
	progDab = progComp = vaoDab = vaoComp = vboCorner = vboInst = fbo = tex = 0;
	w = h = 0;
}

void Renderer::Resize( int width, int height )
{
	if( width == w && height == h && fbo )
		return;
	SavedState st;
	if( tex )
		glDeleteTextures( 1, &tex );
	if( fbo )
		glDeleteFramebuffers( 1, &fbo );
	w = width;
	h = height;
	glGenTextures( 1, &tex );
	glBindTexture( GL_TEXTURE_2D, tex );
	glTexImage2D( GL_TEXTURE_2D, 0, GL_R16F, w, h, 0, GL_RED, GL_FLOAT, nullptr );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
	glGenFramebuffers( 1, &fbo );
	glBindFramebuffer( GL_FRAMEBUFFER, fbo );
	glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0 );
	glViewport( 0, 0, w, h );
	glClearColor( 0.f, 0.f, 0.f, 0.f );
	glClear( GL_COLOR_BUFFER_BIT );
}

void Renderer::Clear()
{
	if( !fbo )
		return;
	SavedState st;
	glBindFramebuffer( GL_FRAMEBUFFER, fbo );
	glViewport( 0, 0, w, h );
	glClearColor( 0.f, 0.f, 0.f, 0.f );
	glClear( GL_COLOR_BUFFER_BIT );
}

void Renderer::Paint( const std::vector< Dab >& dabs )
{
	if( !fbo || dabs.empty() )
		return;
	SavedState st;
	glBindFramebuffer( GL_FRAMEBUFFER, fbo );
	glViewport( 0, 0, w, h );
	glEnable( GL_BLEND );
	glBlendEquation( GL_FUNC_ADD );
	glBlendFunc( GL_ONE, GL_ONE_MINUS_SRC_COLOR );// cov = a + cov (1 - a)
	glUseProgram( progDab );
	glUniform2f( uDabSize, float( w ), float( h ) );
	glBindVertexArray( vaoDab );
	glBindBuffer( GL_ARRAY_BUFFER, vboInst );
	for( size_t from = 0; from < dabs.size(); from += kBatch )
	{
		const size_t n = std::min( kBatch, dabs.size() - from );
		staging.resize( n * 5 );
		for( size_t i = 0; i < n; ++i )
		{
			const Dab& d          = dabs[ from + i ];
			staging[ 5 * i + 0 ] = d.x;
			staging[ 5 * i + 1 ] = d.y;
			staging[ 5 * i + 2 ] = d.size;
			staging[ 5 * i + 3 ] = d.alpha;
			staging[ 5 * i + 4 ] = float( d.kind );
		}
		glBufferData( GL_ARRAY_BUFFER, kBatch * 5 * sizeof( float ), nullptr, GL_STREAM_DRAW );// orphelin
		glBufferSubData( GL_ARRAY_BUFFER, 0, GLsizeiptr( n * 5 * sizeof( float ) ), staging.data() );
		glDrawArraysInstanced( GL_TRIANGLE_STRIP, 0, 4, GLsizei( n ) );
	}
}

void Renderer::Composite( GLuint target, int vx, int vy, int vw, int vh, const float rgba[ 4 ], bool premultiplied )
{
	SavedState st;
	glBindFramebuffer( GL_FRAMEBUFFER, target );
	glViewport( vx, vy, vw, vh );
	glDisable( GL_BLEND );
	glUseProgram( progComp );
	glActiveTexture( GL_TEXTURE0 );
	glBindTexture( GL_TEXTURE_2D, tex );
	glUniform1i( uCompCov, 0 );
	glUniform4f( uCompColor, rgba[ 0 ], rgba[ 1 ], rgba[ 2 ], tex ? rgba[ 3 ] : 0.f );
	glUniform1i( uCompPremul, premultiplied ? 1 : 0 );
	glBindVertexArray( vaoComp );
	glDrawArrays( GL_TRIANGLES, 0, 3 );
}

}// namespace t2g
