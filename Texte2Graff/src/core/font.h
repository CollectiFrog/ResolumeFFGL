#pragma once
// Glyphes mono-trait communs aux deux polices.
// Unités « Hershey » de la maquette : y vers le bas, capitale à y = -12, ligne de base à y = 9 (21 unités).
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace t2g
{
struct Vec2
{
	float x, y;
};
using Stroke = std::vector< Vec2 >;

struct Glyph
{
	float L = 0.f, R = 0.f;    // bornes d'avance
	std::vector< Stroke > st;  // traits dans l'ordre du geste
};

struct FontMetrics
{
	float cap    = -12.f;
	float base   = 9.f;
	float bottom = 15.f;// bas des descendantes
	float space  = 8.f; // avance de l'espace
};

class GlyphSource
{
public:
	virtual ~GlyphSource() = default;
	// nullptr si le caractère n'existe pas dans la police.
	virtual const Glyph* GetGlyph( char32_t cp ) = 0;
	virtual FontMetrics Metrics() = 0;
	// Échelle horizontale restant à appliquer (1 si la police gère la largeur elle-même).
	virtual float XScale( float largeurPercent ) const = 0;
	// Prépare la police pour une largeur donnée (axe variable pour les TTF).
	virtual void SetWidth( float /*largeurPercent*/ ) {}
};

// Ordre et sens des traits façon graffeur : verticaux et courbes de gauche à droite,
// barres horizontales ensuite de haut en bas ; les boucles démarrent en haut.
std::vector< Stroke > OrderStrokes( std::vector< Stroke > st );

// Police Industrielle : Relief SingleLine, embarquée.
std::unique_ptr< GlyphSource > MakeReliefFont();

// Police à contours (TTF/OTF, variable ou non), tracée sur son squelette.
// Renvoie nullptr si le fichier est illisible ; error décrit la cause.
std::unique_ptr< GlyphSource > MakeSkeletonFont( std::vector< unsigned char > fileData, std::string& error );

}// namespace t2g
