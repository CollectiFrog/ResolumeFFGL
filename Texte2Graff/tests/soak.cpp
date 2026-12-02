// Endurance : simule une soirée à 60 i/s, avec changements de texte, de réglages, Effacer et
// relances, et vérifie que rien ne grossit. Argument : durée simulée en secondes (21600 = 6 h).
#include "core/engine.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace t2g;

int main( int argc, char** argv )
{
	const double seconds = argc > 1 ? std::atof( argv[ 1 ] ) : 21600.0;
	const char* names[]  = { "Collecti'FROG", "DJ M\xC3\xA9lodie", "Techno Cambrousse", "K\xC3\xA9lia & Bou", "ROBOTNIK", "Mar-Lo!",
							 "Les Grenouilles du Bocage", "" };
	auto font = MakeReliefFont();
	Engine e;
	e.SetFonts( font.get(), nullptr );
	e.SetViewport( 1920, 1080 );
	Params p;
	e.SetParams( p );
	Rng r( 42 );

	std::vector< Dab > out;
	size_t maxFrame = 0, totalDabs = 0, restarts = 0, maxCap = 0;
	const auto t0       = std::chrono::steady_clock::now();
	const long frames   = long( seconds * 60.0 );
	for( long i = 0; i < frames; ++i )
	{
		// Toutes les ~40 s, la régie touche à quelque chose.
		if( i % 2400 == 0 && i > 0 )
		{
			const float k = r.next();
			if( k < 0.4f )
			{
				p.texte = names[ int( r.next() * 8 ) % 8 ];
				++restarts;
			}
			else if( k < 0.6f )
			{
				p.taille  = r.range( 10.f, 100.f );
				p.style   = r.next() < 0.5f ? Style::Lisible : Style::Artistique;
				p.vitesse = r.range( 0.25f, 4.f );
			}
			else if( k < 0.7f )
				e.Effacer();
			else if( k < 0.8f )
				e.SetViewport( r.next() < 0.5f ? 1920 : 1280, r.next() < 0.5f ? 1080 : 720 );
			else
			{
				e.Taguer();
				++restarts;
			}
			e.SetParams( p );
		}
		// Un potard tourné en continu pendant 2 s, de temps en temps.
		if( ( i / 600 ) % 17 == 3 )
		{
			p.angle = float( ( i % 600 ) / 10 ) - 30.f;
			e.SetParams( p );
		}
		out.clear();
		bool clear = false;
		e.Advance( 1.0 / 60.0, out, clear );
		maxFrame = std::max( maxFrame, out.size() );
		maxCap   = std::max( maxCap, out.capacity() );
		totalDabs += out.size();
		(void)e.TakeMessages();
	}
	const double wall = std::chrono::duration< double >( std::chrono::steady_clock::now() - t0 ).count();
	std::printf( "%.0f s simulées en %.1f s : %zu relances, %zu dabs, %zu dabs au plus par image (re-rendus compris)\n", seconds, wall,
				 restarts, totalDabs, maxFrame );
	// Garde-fou : un re-rendu complet reste sous le million de dabs.
	return maxFrame < 1000000 ? 0 : 1;
}
