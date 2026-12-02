#include "engine.h"
#include "text.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace t2g
{
namespace
{
constexpr float kTau = 6.2831853f;
// Au-delà, un re-rendu ne rejoue pas tout (10 minutes de simulation).
constexpr uint64_t kMaxReplaySteps = uint64_t( 600.0 / Engine::kStep );
}// namespace

Engine::Engine()
{
	params.texte.clear();// le premier SetParams avec un texte lance le tag
}

void Engine::SetFonts( GlyphSource* industrielle, GlyphSource* unionGothic )
{
	fontIndus = industrielle;
	fontUnion = unionGothic;
	if( hasTag )
		shapeDirty = true;
}

void Engine::SetViewport( int width, int height )
{
	width  = std::max( 16, width );
	height = std::max( 16, height );
	if( width == W && height == H )
		return;
	W = width;
	H = height;
	if( hasTag )
	{
		shapeDirty   = true;
		sinceRebuild = 1e9;// le tampon change de taille : re-rendu immédiat
	}
}

void Engine::SetParams( const Params& p )
{
	const bool textChanged = p.texte != params.texte;
	params                 = p;
	params.vitesse         = std::clamp( params.vitesse, 0.25f, 4.f );
	if( textChanged )
	{
		std::u32string t = NormalizeText( params.texte );
		if( t != text )
		{
			text = std::move( t );
			Taguer();
		}
		return;
	}
	if( hasTag && !SameShape( params, built ) )
		shapeDirty = true;
}

void Engine::Taguer()
{
	needRestart = true;
}

void Engine::Effacer()
{
	needRestart = false;
	shapeDirty  = false;
	hasTag      = false;
	pendingClear = true;
	sim          = Sim{};
}

GlyphSource* Engine::CurrentFont()
{
	if( params.police == FontChoice::UnionGothic )
	{
		if( fontUnion )
			return fontUnion;
		if( !warnedUnion )
		{
			messages.push_back( "Union Gothic introuvable : rendu en Industrielle. Copier union_gothic-variable.ttf à côté du plugin." );
			warnedUnion = true;
		}
	}
	return fontIndus;
}

void Engine::Rebuild()
{
	built        = params;
	shapeDirty   = false;
	sinceRebuild = 0.0;
	shape        = TagShape{};
	tl           = Timeline{};
	GlyphSource* font = CurrentFont();
	if( !font || text.empty() )
		return;
	for( char32_t c : text )
		if( c != U' ' && !font->GetGlyph( c ) && warnedChars.find( c ) == std::u32string::npos )
		{
			warnedChars.push_back( c );
			messages.push_back( "Caractère absent de la police, remplacé par une espace : " + ToUtf8( std::u32string( 1, c ) ) );
		}
	shape = BuildTag( text, params, *font, W, H );
	tl    = MakeTimeline( shape );
	dtRef = shape.step / std::max( 1e-3f, tl.v0 );
}

void Engine::Restart( std::vector< Dab >& out )
{
	(void)out;
	Rebuild();
	sim       = Sim{};
	sim.rng   = Rng( shape.seed ^ 0x51ED270Bu );
	acc       = 0.0;
	dabsTotal = 0;
	hasTag    = !tl.strokes.empty();
}

void Engine::Replay( std::vector< Dab >& out )
{
	const float tOld        = sim.t;
	const uint64_t stepsOld = std::min( sim.steps, kMaxReplaySteps );
	Restart( out );
	if( !hasTag )
		return;
	while( sim.steps < stepsOld )
	{
		const uint64_t before = sim.steps;
		Step( kStep, tOld, out );
		if( sim.steps == before )// plus rien ne bouge
			break;
	}
}

void Engine::Advance( double dt, std::vector< Dab >& out, bool& clear )
{
	clear = false;
	if( pendingClear )
	{
		clear        = true;
		pendingClear = false;
	}
	dt = std::clamp( dt, 0.0, 0.25 );
	sinceRebuild += dt;
	if( needRestart )
	{
		needRestart = false;
		Restart( out );
		clear = true;
	}
	else if( shapeDirty && hasTag && sinceRebuild >= kRebuildThrottle )
	{
		Replay( out );
		clear = true;
	}
	if( !hasTag )
		return;
	acc += dt;
	while( acc >= kStep )
	{
		acc -= kStep;
		Step( kStep, std::numeric_limits< float >::max(), out );
	}
}

void Engine::Step( double dtd, float tCap, std::vector< Dab >& out )
{
	const float dt = float( dtd );
	bool moving    = !sim.done;
	for( const Drip& d : sim.drips )
		moving = moving || !d.done;
	if( !moving )
		return;
	if( !sim.done )
	{
		sim.t         = std::min( sim.t + dt * params.vitesse * kTempo, tCap );
		// La peinture déposée suit le geste de référence : Vitesse change le tempo, pas l'aspect du trait.
		while( sim.cur < tl.strokes.size() )
		{
			const TimedStroke& s = tl.strokes[ sim.cur ];
			const size_t n       = s.ti.size();
			if( sim.k < n && s.ti[ sim.k ] > sim.t )
				break;
			while( sim.k < n && s.ti[ sim.k ] <= sim.t )
			{
				Deposit( s.p[ 2 * sim.k ], s.p[ 2 * sim.k + 1 ], s.dts[ sim.k ], s.thin, out );
				++sim.k;
			}
			if( sim.k < n )
				break;
			++sim.cur;
			sim.k = 0;
		}
		if( sim.t >= tl.total )
			sim.done = true;
	}
	StepDrips( dt, out );
	++sim.steps;
}

void Engine::Deposit( float x, float y, float dt, bool thin, std::vector< Dab >& out )
{
	Rng& R            = sim.rng;
	const float w     = std::max( 2.f, params.epaisseur / 100.f * shape.cap * ( thin ? 0.45f : 1.f ) );
	const float ratio = dt / dtRef, spray = params.overspray / 100.f, dr = params.coulures / 100.f;
	const size_t before = out.size();

	const float D = w * 1.45f * ( 1.f + 0.08f * std::clamp( ratio - 1.5f, 0.f, 5.f ) );
	out.push_back( { x, y, D, std::min( 1.f, 0.3f * std::min( ratio, 3.5f ) ), DabKind::Soft } );

	const int n   = std::min( 70, int( std::lround( spray * dt * 9000.f * ( w / 14.f ) ) ) );
	const float k = std::max( 1.f, w / 14.f );
	for( int i = 0; i < n; ++i )
	{
		const float r = std::fabs( R.gauss() ) * w * ( 0.9f + spray * 0.8f ), a = R.next() * kTau;
		const float s = ( 0.6f + R.next() * 1.4f ) * k;
		out.push_back( { x + std::cos( a ) * r, y + std::sin( a ) * r, s, 0.1f + R.next() * 0.3f, DabKind::Square } );
	}

	if( dr > 0.f && !thin )
	{
		sim.wet += dt * ( 1.f + std::max( 0.f, ratio - 1.5f ) * 0.6f );
		if( sim.wet > ( 0.5f / dr ) * R.range( 0.5f, 1.5f ) && float( sim.drips.size() ) < 4.f + dr * 14.f )
		{
			Drip d;
			d.x    = x + R.gauss() * w * 0.2f;
			d.y    = y + w * 0.25f;
			d.vy   = R.range( 0.3f, 0.7f ) * shape.cap;
			d.len  = R.range( 0.25f, 1.35f ) * shape.cap * ( 0.5f + dr );
			d.w    = w * R.range( 0.2f, 0.34f );
			d.tr   = 0.f;
			d.done = false;
			sim.drips.push_back( d );
			sim.wet = 0.f;
		}
	}
	dabsTotal += out.size() - before;
}

void Engine::StepDrips( float dt, std::vector< Dab >& out )
{
	Rng& R            = sim.rng;
	const float jit   = 0.4f * std::sqrt( dt * 60.f );// même errance que la maquette à 60 i/s
	for( Drip& d : sim.drips )
	{
		if( d.done )
			continue;
		const float dy = d.vy * dt, nx = d.x + ( R.next() - 0.5f ) * jit;
		const float lw = std::max( 1.f, d.w * ( 1.f - 0.4f * d.tr / d.len ) );
		d.vy *= std::exp( -dt * 0.5f );
		d.x = nx;
		d.y += dy;
		d.tr += dy;
		out.push_back( { d.x, d.y, lw, 0.95f, DabKind::Disc } );
		++dabsTotal;
		if( d.tr >= d.len || d.vy < 3.f )
		{
			d.done = true;
			out.push_back( { d.x, d.y, lw * 1.6f, 0.95f, DabKind::Disc } );
			++dabsTotal;
		}
	}
}

EngineStats Engine::Stats() const
{
	EngineStats s;
	s.hasTag   = hasTag;
	s.strokes  = tl.strokes.size();
	s.progress = tl.total > 0.f ? std::min( 1.f, sim.t / tl.total ) : 0.f;
	s.duration = tl.total / ( params.vitesse * kTempo );
	bool drips = false;
	for( const Drip& d : sim.drips )
		drips = drips || !d.done;
	s.active    = hasTag && ( !sim.done || drips );
	s.dabsTotal = dabsTotal;
	return s;
}

std::vector< std::string > Engine::TakeMessages()
{
	std::vector< std::string > m;
	m.swap( messages );
	return m;
}

}// namespace t2g
