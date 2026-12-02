#pragma once
// Du texte aux traits placés sur l'image, puis au geste dans le temps (portage de la maquette).
#include "font.h"
#include "params.h"
#include <string>
#include <vector>

namespace t2g
{
enum class Gap : uint8_t
{
	None,  // trait enchaîné sans lever la bombe (liaison)
	Stroke,// nouveau trait dans la même lettre
	Letter,
	Word,
	Line,
};

struct TagStroke
{
	std::vector< float > p;// x, y en pixels (origine en haut à gauche)
	bool thin = false;     // liaison fine
	Gap gap   = Gap::Stroke;
};

struct TagShape
{
	std::vector< TagStroke > strokes;
	float cap  = 0.f;// hauteur de capitale en pixels
	float step = 2.f;// pas d'échantillonnage en pixels
	uint32_t seed = 0;
};

// Mise en page. fonts : la police choisie (déjà réglée à la bonne largeur).
TagShape BuildTag( const std::u32string& text, const Params& prm, GlyphSource& font, int W, int H );

struct TimedStroke
{
	std::vector< float > p;  // points
	std::vector< float > ti; // instant de passage (secondes, geste de référence)
	std::vector< float > dts;// durée passée sur chaque point (pour la quantité de peinture)
	bool thin = false;
};

struct Timeline
{
	std::vector< TimedStroke > strokes;
	float total = 0.f;// durée du geste de référence
	float v0    = 1.f;// vitesse de référence, px/s
};

// Geste de référence : un graffeur rapide. Le rendu le joue à kTempo × Vitesse.
Timeline MakeTimeline( const TagShape& shape );

// 1× = un nom de 8 lettres en ~15 s (le geste de référence est 4 fois plus vif).
constexpr float kTempo = 0.25f;

}// namespace t2g
