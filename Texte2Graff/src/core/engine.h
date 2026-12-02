#pragma once
// Simulation de la bombe : rejoue le geste dans le temps et produit des « dabs » de peinture.
// Aucune dépendance à OpenGL : testable seule, déterministe (même réglages → mêmes dabs).
#include "font.h"
#include "params.h"
#include "rng.h"
#include "tag.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace t2g
{
enum class DabKind : uint8_t
{
	Soft,  // tampon du jet, bord doux
	Square,// gouttelette d'overspray
	Disc,  // coulure, bord net
};

struct Dab
{
	float x, y;  // centre, pixels, origine en haut à gauche
	float size;  // diamètre ou côté, pixels
	float alpha; // couverture apportée (0…1)
	DabKind kind;
};

struct EngineStats
{
	bool active      = false;// un tag est en cours ou des coulures coulent
	bool hasTag      = false;
	float progress   = 0.f;  // 0…1 du tracé
	float duration   = 0.f;  // durée du tracé à la vitesse courante, secondes
	size_t strokes   = 0;
	size_t dabsTotal = 0;
};

class Engine
{
public:
	// Le pas fixe de la simulation (secondes réelles).
	static constexpr double kStep = 1.0 / 120.0;
	// Délai entre deux re-rendus quand un réglage de forme bouge en continu.
	static constexpr double kRebuildThrottle = 0.2;

	Engine();

	// Polices : la police industrielle est toujours là ; Union Gothic peut manquer.
	void SetFonts( GlyphSource* industrielle, GlyphSource* unionGothic );
	void SetViewport( int width, int height );
	void SetParams( const Params& p );
	const Params& GetParams() const { return params; }

	void Taguer(); // repart de zéro avec le texte courant
	void Effacer();// vide le mur, plus rien ne se peint jusqu'au prochain Taguer ou Texte

	// Avance de dt secondes réelles. Remplit « out » avec les dabs à peindre ;
	// « clear » passe à vrai quand le mur doit être vidé avant de les peindre.
	void Advance( double dt, std::vector< Dab >& out, bool& clear );

	EngineStats Stats() const;
	// Messages pour le log de l'hôte (police absente, caractère manquant…), vidés à la lecture.
	std::vector< std::string > TakeMessages();

private:
	struct Drip
	{
		float x, y, vy, len, w, tr;
		bool done;
	};
	struct Sim
	{
		float t      = 0.f;// temps du geste de référence
		size_t cur   = 0;  // trait en cours
		size_t k     = 0;  // point suivant dans ce trait
		float wet    = 0.f;
		bool done    = false;
		uint64_t steps = 0;// pas joués pendant que quelque chose bougeait
		std::vector< Drip > drips;
		Rng rng{ 1 };
	};

	void Rebuild();                          // nouvelle forme depuis le texte et les réglages
	void Restart( std::vector< Dab >& out ); // repart de zéro
	void Replay( std::vector< Dab >& out );  // re-rend jusqu'à la progression courante
	void Step( double dt, float tCap, std::vector< Dab >& out );
	void Deposit( float x, float y, float dt, bool thin, std::vector< Dab >& out );
	void StepDrips( float dt, std::vector< Dab >& out );
	GlyphSource* CurrentFont();

	GlyphSource* fontIndus = nullptr;
	GlyphSource* fontUnion = nullptr;
	int W = 1920, H = 1080;
	Params params;
	Params built;// réglages de la forme en place
	std::u32string text;
	bool hasTag       = false;
	bool needRestart  = false;
	bool shapeDirty   = false;
	double sinceRebuild = 1e9;
	double acc        = 0.0;
	TagShape shape;
	Timeline tl;
	float dtRef = 1.f;
	Sim sim;
	size_t dabsTotal = 0;
	std::vector< std::string > messages;
	bool warnedUnion = false;
	bool pendingClear = false;
	std::u32string warnedChars;
};

}// namespace t2g
