#pragma once
#include <ffgl/FFGLLog.h>
#include <ffgl/FFGLPluginSDK.h>

#include "../core/engine.h"
#include "../render/renderer.h"

#include <chrono>
#include <memory>
#include <string>
#include <vector>

// Index des paramètres : l'ordre d'affichage dans Arena (voir INTERFACE.md).
// Ne jamais réordonner : les compositions Arena enregistrent les paramètres par index.
enum ParamId : unsigned int
{
	P_TEXTE,
	P_TAGUER,
	P_EFFACER,
	P_POLICE,
	P_STYLE,
	P_LARGEUR,
	P_INCLINAISON,
	P_SERRAGE,
	P_DESORDRE,
	P_TREMBLE,
	P_SOULIGNE,
	P_VARIANTE,
	P_POSX,
	P_POSY,
	P_TAILLE,
	P_ANGLE,
	P_COULEUR_H,
	P_COULEUR_S,
	P_COULEUR_B,
	P_COULEUR_A,
	P_EPAISSEUR,
	P_OVERSPRAY,
	P_COULURES,
	P_VITESSE,
	P_COUNT
};

class Texte2Graff : public CFFGLPlugin
{
public:
	Texte2Graff();
	~Texte2Graff() override;

	FFResult InitGL( const FFGLViewportStruct* vp ) override;
	FFResult DeInitGL() override;
	FFResult ProcessOpenGL( ProcessOpenGLStruct* pGL ) override;
	unsigned int Connect() override;

	FFResult SetFloatParameter( unsigned int index, float value ) override;
	FFResult SetTextParameter( unsigned int index, const char* value ) override;
	float GetFloatParameter( unsigned int index ) override;
	char* GetTextParameter( unsigned int index ) override;

private:
	void PushParams();
	void Log( const std::string& msg );

	float values[ P_COUNT ] = {};
	std::string texte;
	t2g::Params params;

	std::unique_ptr< t2g::GlyphSource > fontIndus, fontUnion;
	t2g::Engine engine;
	t2g::Renderer renderer;
	bool glReady = false;
	std::vector< t2g::Dab > dabs;

	using Clock = std::chrono::steady_clock;
	Clock::time_point lastFrame;
	bool hasLastFrame = false;

	// Mode démo : le texte « #demo » enchaîne des noms d'exemple (essais hors soirée).
	bool demo        = false;
	int demoIndex    = 0;
	double demoWait  = 0.0;
};
