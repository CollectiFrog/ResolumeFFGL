#pragma once
// Paramètres de la source, dans les unités affichées par Arena (voir INTERFACE.md).
#include <string>

namespace t2g
{
enum class FontChoice : int
{
	Industrielle = 0,
	UnionGothic  = 1,
};

enum class Style : int
{
	Lisible    = 0,
	Artistique = 1,
};

struct Params
{
	std::string texte     = "Collecti'FROG";
	FontChoice police     = FontChoice::Industrielle;
	Style style           = Style::Lisible;
	float largeur         = 85.f; // %
	float inclinaison     = 10.f; // degrés
	float serrage         = 0.f;  // % de la hauteur de capitale
	float desordre        = 30.f; // %
	float tremble         = 25.f; // %
	bool souligne         = false;
	int variante          = 0;
	float posx            = 50.f; // % de la largeur
	float posy            = 45.f; // % de la hauteur, 0 = haut
	float taille          = 70.f; // % de la largeur
	float angle           = 0.f;  // degrés
	float epaisseur       = 10.f; // % de la hauteur de capitale
	float overspray       = 50.f; // %
	float coulures        = 40.f; // %
	float vitesse         = 1.f;  // ×
};

// Tout ce qui change la forme ou la peinture du tag (et donc impose un re-rendu).
// La couleur, l'opacité et la vitesse n'en font pas partie.
inline bool SameShape( const Params& a, const Params& b )
{
	return a.police == b.police && a.style == b.style && a.largeur == b.largeur && a.inclinaison == b.inclinaison &&
		   a.serrage == b.serrage && a.desordre == b.desordre && a.tremble == b.tremble && a.souligne == b.souligne &&
		   a.variante == b.variante && a.posx == b.posx && a.posy == b.posy && a.taille == b.taille && a.angle == b.angle &&
		   a.epaisseur == b.epaisseur && a.overspray == b.overspray && a.coulures == b.coulures;
}

}// namespace t2g
