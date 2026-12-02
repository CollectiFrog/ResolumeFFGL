// windows.h complet avant FFGL.h, qui l'inclut amputé (NONLS…) : il faut WideCharToMultiByte.
#if defined( _WIN32 )
#	include <windows.h>
#endif

#include "Texte2Graff.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>

static CFFGLPluginInfo PluginInfo( PluginFactory< Texte2Graff >,// création
								   "CFT2",                        // identifiant unique (4 caractères)
								   "Texte2Graff",                 // nom affiché
								   2,                             // API FFGL, majeure
								   1,                             // API FFGL, mineure
								   1,                             // version du plugin, majeure
								   0,                             // version du plugin, mineure
								   FF_SOURCE,
								   "Un texte devient un tag a la bombe, peint en direct.",
								   "Collecti'FROG - Texte2Graff V1" );

namespace
{
// Union Gothic n'est pas dans le dépôt (licence) : on la cherche à côté du plugin.
const wchar_t* const kFontPatterns[] = { L"union_gothic*.ttf", L"UnionGothic*.ttf", L"union_gothic*.otf", L"UnionGothic*.otf" };

std::vector< unsigned char > ReadFile( const std::wstring& path )
{
	std::vector< unsigned char > data;
#if defined( _WIN32 )
	HANDLE f = CreateFileW( path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr );
	if( f == INVALID_HANDLE_VALUE )
		return data;
	LARGE_INTEGER size{};
	if( GetFileSizeEx( f, &size ) && size.QuadPart > 0 && size.QuadPart < ( 64ll << 20 ) )
	{
		data.resize( size_t( size.QuadPart ) );
		DWORD got = 0;
		if( !::ReadFile( f, data.data(), DWORD( data.size() ), &got, nullptr ) || got != data.size() )
			data.clear();
	}
	CloseHandle( f );
#else
	(void)path;
#endif
	return data;
}

std::string Narrow( const std::wstring& w )
{
#if defined( _WIN32 )
	const int n = WideCharToMultiByte( CP_UTF8, 0, w.c_str(), int( w.size() ), nullptr, 0, nullptr, nullptr );
	std::string s( size_t( std::max( 0, n ) ), '\0' );
	WideCharToMultiByte( CP_UTF8, 0, w.c_str(), int( w.size() ), s.data(), n, nullptr, nullptr );
	return s;
#else
	return std::string( w.begin(), w.end() );
#endif
}

// Dossier du plugin (la DLL), avec la barre finale.
std::wstring PluginDir()
{
#if defined( _WIN32 )
	HMODULE mod = nullptr;
	if( !GetModuleHandleExW( GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
							 reinterpret_cast< LPCWSTR >( &PluginDir ), &mod ) )
		return L"";
	wchar_t buf[ MAX_PATH * 2 ] = {};
	const DWORD n               = GetModuleFileNameW( mod, buf, DWORD( sizeof( buf ) / sizeof( buf[ 0 ] ) ) );
	std::wstring p( buf, n );
	const size_t slash = p.find_last_of( L"\\/" );
	return slash == std::wstring::npos ? L"" : p.substr( 0, slash + 1 );
#else
	return L"";
#endif
}

std::wstring FindUnionGothic()
{
#if defined( _WIN32 )
	const std::wstring dir = PluginDir();
	for( const wchar_t* pat : kFontPatterns )
	{
		WIN32_FIND_DATAW fd{};
		HANDLE h = FindFirstFileW( ( dir + pat ).c_str(), &fd );
		if( h == INVALID_HANDLE_VALUE )
			continue;
		FindClose( h );
		return dir + fd.cFileName;
	}
#endif
	return L"";
}

void HsbToRgb( float h, float s, float v, float out[ 3 ] )
{
	h            = h - std::floor( h );
	const float i = std::floor( h * 6.f ), f = h * 6.f - i;
	const float p = v * ( 1.f - s ), q = v * ( 1.f - s * f ), t = v * ( 1.f - s * ( 1.f - f ) );
	switch( int( i ) % 6 )
	{
	case 0: out[ 0 ] = v, out[ 1 ] = t, out[ 2 ] = p; break;
	case 1: out[ 0 ] = q, out[ 1 ] = v, out[ 2 ] = p; break;
	case 2: out[ 0 ] = p, out[ 1 ] = v, out[ 2 ] = t; break;
	case 3: out[ 0 ] = p, out[ 1 ] = q, out[ 2 ] = v; break;
	case 4: out[ 0 ] = t, out[ 1 ] = p, out[ 2 ] = v; break;
	default: out[ 0 ] = v, out[ 1 ] = p, out[ 2 ] = q; break;
	}
}

// Sortie en alpha prémultiplié (fond transparent, calques empilables). À confirmer dans Arena :
// voir CHECKLIST.md, « Bords du tag ».
constexpr bool kPremultipliedOutput = true;

struct RangeDef
{
	ParamId id;
	const char* name;
	float lo, hi, def;
	const char* group;
};

const RangeDef kRanges[] = {
	{ P_LARGEUR, "Largeur", 50.f, 200.f, 85.f, "Lettrage" },
	{ P_INCLINAISON, "Inclinaison", -10.f, 30.f, 10.f, "Lettrage" },
	{ P_SERRAGE, "Serrage", -30.f, 30.f, 0.f, "Lettrage" },
	{ P_DESORDRE, "Desordre", 0.f, 100.f, 30.f, "Lettrage" },
	{ P_TREMBLE, "Tremble", 0.f, 100.f, 25.f, "Lettrage" },
	{ P_POSX, "Position X", 0.f, 100.f, 50.f, "Placement" },
	{ P_POSY, "Position Y", 0.f, 100.f, 45.f, "Placement" },
	{ P_TAILLE, "Taille", 10.f, 100.f, 70.f, "Placement" },
	{ P_ANGLE, "Angle", -30.f, 30.f, 0.f, "Placement" },
	{ P_EPAISSEUR, "Epaisseur", 2.f, 30.f, 10.f, "Bombe" },
	{ P_OVERSPRAY, "Overspray", 0.f, 100.f, 50.f, "Bombe" },
	{ P_COULURES, "Coulures", 0.f, 100.f, 40.f, "Bombe" },
	{ P_VITESSE, "Vitesse", 0.25f, 4.f, 1.f, "Geste" },
};

// #F3F0E8, blanc chaud.
const char* const kDemoTexts[] = { "Collecti'FROG", "DJ Mélodie", "Techno Cambrousse", "Kélia & Bou", "ROBOTNIK",
									"Mar-Lo !", "L'Étang 22", "Les Grenouilles du Bocage" };
std::string DemoText( int i )
{
	const int n = int( sizeof( kDemoTexts ) / sizeof( kDemoTexts[ 0 ] ) );
	return kDemoTexts[ ( ( i % n ) + n ) % n ];
}

constexpr float kDefH = 0.1202f, kDefS = 0.0453f, kDefB = 0.9529f;
}// namespace

Texte2Graff::Texte2Graff()
{
	SetMinInputs( 0 );
	SetMaxInputs( 0 );

	texte = params.texte;
	SetParamInfo( P_TEXTE, "Texte", FF_TYPE_TEXT, texte.c_str() );
	SetParamInfo( P_TAGUER, "Taguer", FF_TYPE_EVENT, false );
	SetParamInfo( P_EFFACER, "Effacer", FF_TYPE_EVENT, false );

	SetOptionParamInfo( P_POLICE, "Police", 2, 0.f );
	SetParamElementInfo( P_POLICE, 0, "Industrielle", 0.f );
	SetParamElementInfo( P_POLICE, 1, "Union Gothic", 1.f );
	SetParamGroup( P_POLICE, "Lettrage" );
	SetOptionParamInfo( P_STYLE, "Style", 2, 0.f );
	SetParamElementInfo( P_STYLE, 0, "Lisible", 0.f );
	SetParamElementInfo( P_STYLE, 1, "Artistique", 1.f );
	SetParamGroup( P_STYLE, "Lettrage" );

	SetParamInfo( P_SOULIGNE, "Souligne", FF_TYPE_BOOLEAN, false );
	SetParamGroup( P_SOULIGNE, "Lettrage" );
	SetParamInfo( P_VARIANTE, "Variante", FF_TYPE_INTEGER, 0.f );
	SetParamRange( P_VARIANTE, 0.f, 99.f );
	SetParamGroup( P_VARIANTE, "Lettrage" );

	SetParamInfo( P_COULEUR_H, "Couleur", FF_TYPE_HUE, kDefH );
	SetParamInfo( P_COULEUR_S, "Couleur Saturation", FF_TYPE_SATURATION, kDefS );
	SetParamInfo( P_COULEUR_B, "Couleur Luminosite", FF_TYPE_BRIGHTNESS, kDefB );
	SetParamInfo( P_COULEUR_A, "Couleur Alpha", FF_TYPE_ALPHA, 1.f );
	for( unsigned int i = P_COULEUR_H; i <= P_COULEUR_A; ++i )
		SetParamGroup( i, "Bombe" );
	values[ P_COULEUR_H ] = kDefH;
	values[ P_COULEUR_S ] = kDefS;
	values[ P_COULEUR_B ] = kDefB;
	values[ P_COULEUR_A ] = 1.f;

	for( const RangeDef& r : kRanges )
	{
		SetParamInfo( r.id, r.name, FF_TYPE_STANDARD, r.def );
		SetParamRange( r.id, r.lo, r.hi );
		SetParamGroup( r.id, r.group );
		values[ r.id ] = r.def;
	}

	fontIndus = t2g::MakeReliefFont();
	const std::wstring ug = FindUnionGothic();
	if( !ug.empty() )
	{
		std::string err;
		fontUnion = t2g::MakeSkeletonFont( ReadFile( ug ), err );
		if( fontUnion )
			Log( "Union Gothic chargee : " + Narrow( ug ) );
		else
			Log( "Union Gothic illisible (" + err + ") : " + Narrow( ug ) );
	}
	else
	{
		Log( "Union Gothic absente du dossier du plugin " + Narrow( PluginDir() ) + " : seule Industrielle est disponible." );
	}
	engine.SetFonts( fontIndus.get(), fontUnion.get() );
	PushParams();
}

Texte2Graff::~Texte2Graff() = default;

void Texte2Graff::Log( const std::string& msg )
{
	FFGLLog::LogToHost( ( "Texte2Graff : " + msg ).c_str() );
}

FFResult Texte2Graff::InitGL( const FFGLViewportStruct* vp )
{
	currentViewport = *vp;
	std::string err;
	if( !renderer.Init( err ) )
	{
		Log( "OpenGL : " + err );
		renderer.Release();
		return FF_FAIL;
	}
	glReady = true;
	return CFFGLPlugin::InitGL( vp );
}

FFResult Texte2Graff::DeInitGL()
{
	renderer.Release();
	glReady = false;
	return FF_SUCCESS;
}

unsigned int Texte2Graff::Connect()
{
	// Le clip est (re)lancé : le tag repart de zéro.
	engine.Taguer();
	hasLastFrame = false;
	return FF_SUCCESS;
}

FFResult Texte2Graff::ProcessOpenGL( ProcessOpenGLStruct* pGL )
{
	if( !glReady )
		return FF_FAIL;

	const Clock::time_point now = Clock::now();
	double dt                   = 0.0;
	if( hasLastFrame )
	{
		dt = std::chrono::duration< double >( now - lastFrame ).count();
		if( dt > 1.0 )// le clip ne jouait plus : on le relance comme un nouveau tag
		{
			engine.Taguer();
			dt = 0.0;
		}
	}
	lastFrame    = now;
	hasLastFrame = true;

	const int W = int( currentViewport.width ), H = int( currentViewport.height );
	engine.SetViewport( W, H );
	if( renderer.Width() != W || renderer.Height() != H )
		renderer.Resize( W, H );

	dabs.clear();
	bool clear = false;
	if( demo )
	{
		const t2g::EngineStats st = engine.Stats();
		demoWait                  = ( st.hasTag && !st.active ) ? demoWait + dt : 0.0;
		if( demoWait > 3.0 )// tag fini et sec depuis 3 s : nom suivant
		{
			++demoIndex;
			demoWait = 0.0;
			PushParams();
		}
	}
	engine.Advance( dt, dabs, clear );
	for( const std::string& m : engine.TakeMessages() )
		Log( m );
	if( clear )
		renderer.Clear();
	renderer.Paint( dabs );

	float rgba[ 4 ];
	HsbToRgb( values[ P_COULEUR_H ], values[ P_COULEUR_S ], values[ P_COULEUR_B ], rgba );
	rgba[ 3 ] = values[ P_COULEUR_A ];
	renderer.Composite( pGL->HostFBO, int( currentViewport.x ), int( currentViewport.y ), W, H, rgba, kPremultipliedOutput );
	return FF_SUCCESS;
}

void Texte2Graff::PushParams()
{
	params.texte       = demo ? DemoText( demoIndex ) : texte;
	params.police      = values[ P_POLICE ] > 0.5f ? t2g::FontChoice::UnionGothic : t2g::FontChoice::Industrielle;
	params.style       = values[ P_STYLE ] > 0.5f ? t2g::Style::Artistique : t2g::Style::Lisible;
	params.largeur     = values[ P_LARGEUR ];
	params.inclinaison = values[ P_INCLINAISON ];
	params.serrage     = values[ P_SERRAGE ];
	params.desordre    = values[ P_DESORDRE ];
	params.tremble     = values[ P_TREMBLE ];
	params.souligne    = values[ P_SOULIGNE ] > 0.5f;
	params.variante    = int( std::lround( values[ P_VARIANTE ] ) ) + ( demo ? demoIndex : 0 );
	params.posx        = values[ P_POSX ];
	params.posy        = values[ P_POSY ];
	params.taille      = values[ P_TAILLE ];
	params.angle       = values[ P_ANGLE ];
	params.epaisseur   = values[ P_EPAISSEUR ];
	params.overspray   = values[ P_OVERSPRAY ];
	params.coulures    = values[ P_COULURES ];
	params.vitesse     = values[ P_VITESSE ];
	engine.SetParams( params );
}

FFResult Texte2Graff::SetFloatParameter( unsigned int index, float value )
{
	if( index >= P_COUNT || index == P_TEXTE )
		return FF_FAIL;
	if( index == P_TAGUER || index == P_EFFACER )
	{
		const bool press = value > 0.5f && values[ index ] <= 0.5f;
		values[ index ]  = value;
		if( press )
			index == P_TAGUER ? engine.Taguer() : engine.Effacer();
		return FF_SUCCESS;
	}
	if( !std::isfinite( value ) )
		return FF_FAIL;
	for( const RangeDef& r : kRanges )// garde-fou si l'hôte envoie hors plage
		if( r.id == index )
			value = std::clamp( value, r.lo, r.hi );
	if( index == P_VARIANTE )
		value = std::clamp( value, 0.f, 99.f );
	values[ index ] = value;
	if( index < P_COULEUR_H || index > P_COULEUR_A )
		PushParams();
	return FF_SUCCESS;
}

FFResult Texte2Graff::SetTextParameter( unsigned int index, const char* value )
{
	if( index != P_TEXTE )
		return FF_FAIL;
	texte = value ? value : "";
	demo  = texte == "#demo";
	demoIndex = 0;
	demoWait  = 0.0;
	PushParams();
	return FF_SUCCESS;
}

float Texte2Graff::GetFloatParameter( unsigned int index )
{
	return index < P_COUNT ? values[ index ] : 0.f;
}

char* Texte2Graff::GetTextParameter( unsigned int index )
{
	if( index == P_TEXTE )
		return const_cast< char* >( texte.c_str() );
	return (char*)FF_FAIL;
}
