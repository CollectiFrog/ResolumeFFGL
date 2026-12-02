#pragma once
// Squelette d'un glyphe rastérisé : amincissement de Zhang-Suen, puis tracé des branches
// de nœud à nœud, suppression des ergots et fusion des branches les plus droites.
#include <cstdint>
#include <vector>

namespace t2g
{
struct PtF
{
	float x, y;
};
using Polyline = std::vector< PtF >;

// B : image binaire w×h (1 = encre), bordée d'au moins un pixel vide. Modifiée sur place.
void Thin( std::vector< uint8_t >& B, int w, int h );

// Traits du squelette, en coordonnées pixel (centre des pixels à +0,5).
// sw : épaisseur moyenne du trait d'origine, en pixels.
std::vector< Polyline > SkeletonPaths( const std::vector< uint8_t >& B, int w, int h, float sw );

// Simplification de Ramer-Douglas-Peucker (gère les boucles fermées).
Polyline Rdp( const Polyline& pts, float eps );

// Enchaîne : seuil, amincissement, traits, simplification.
std::vector< Polyline > SkeletonizeCoverage( const uint8_t* cov, int w, int h, int pitch, int pad );

}// namespace t2g
