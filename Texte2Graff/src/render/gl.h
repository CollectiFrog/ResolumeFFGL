#pragma once
// Chargeur OpenGL commun au plugin (Windows) et au banc de test (Linux, EGL) : GLEW statique.
#if defined( _WIN32 )
#	ifndef WIN32_LEAN_AND_MEAN
#		define WIN32_LEAN_AND_MEAN
#	endif
#	ifndef NOMINMAX
#		define NOMINMAX
#	endif
#	include <windows.h>
#endif
#include <GL/glew.h>
