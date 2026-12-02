#pragma once
// Rendu OpenGL 4.1 core : les dabs s'accumulent dans un tampon de couverture persistant (R16F),
// puis la couverture est teintée de la couleur courante et posée dans le FBO de l'hôte.
// Toute la couleur est appliquée à la composition : couleur et opacité changent en direct sans re-rendu.
#include "../core/engine.h"
#include "gl.h"

#include <string>
#include <vector>

namespace t2g
{
class Renderer
{
public:
	Renderer() = default;
	~Renderer();
	Renderer( const Renderer& )            = delete;
	Renderer& operator=( const Renderer& ) = delete;

	// Contexte GL courant requis. Faux en cas d'échec (error décrit la cause).
	bool Init( std::string& error );
	void Release();

	// Taille du tampon de couverture ; le vide s'il change de taille.
	void Resize( int width, int height );
	void Clear();
	void Paint( const std::vector< Dab >& dabs );

	// Pose le tag dans le FBO « target » sur le viewport donné.
	// rgba : couleur droite (non prémultipliée). premultiplied : format attendu par l'hôte.
	void Composite( GLuint target, int vx, int vy, int vw, int vh, const float rgba[ 4 ], bool premultiplied );

	int Width() const { return w; }
	int Height() const { return h; }

private:
	struct SavedState;
	GLuint progDab = 0, progComp = 0;
	GLuint vaoDab = 0, vaoComp = 0, vboCorner = 0, vboInst = 0;
	GLuint fbo = 0, tex = 0;
	GLint uDabSize = -1, uCompCov = -1, uCompColor = -1, uCompPremul = -1;
	int w = 0, h = 0;
	std::vector< float > staging;
};

}// namespace t2g
