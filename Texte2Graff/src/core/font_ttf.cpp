// Police à contours (Union Gothic…) tracée sur son squelette.
// FreeType rastérise chaque glyphe à la largeur demandée (axe « wdth » des polices variables),
// puis le squelette donne des traits mono-trait.
#include "font.h"
#include "skeleton.h"

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H

#include <algorithm>
#include <cmath>

namespace t2g
{
namespace
{
constexpr int kPixelSize = 200;// taille de rastérisation (hauteur de capitale ~150 px)
constexpr int kPad       = 3;

FT_ULong Tag( char a, char b, char c, char d )
{
	return ( FT_ULong( a ) << 24 ) | ( FT_ULong( b ) << 16 ) | ( FT_ULong( c ) << 8 ) | FT_ULong( d );
}

class SkeletonFont final : public GlyphSource
{
public:
	~SkeletonFont() override
	{
		if( mm )
			FT_Done_MM_Var( lib, mm );
		if( face )
			FT_Done_Face( face );
		if( lib )
			FT_Done_FreeType( lib );
	}

	bool Open( std::vector< unsigned char > bytes, std::string& error )
	{
		data = std::move( bytes );
		if( FT_Init_FreeType( &lib ) )
		{
			error = "FreeType ne démarre pas";
			return false;
		}
		if( FT_New_Memory_Face( lib, data.data(), FT_Long( data.size() ), 0, &face ) )
		{
			error = "fichier de police illisible";
			return false;
		}
		FT_Set_Pixel_Sizes( face, 0, kPixelSize );
		if( FT_HAS_MULTIPLE_MASTERS( face ) && FT_Get_MM_Var( face, &mm ) == 0 )
		{
			for( FT_UInt i = 0; i < mm->num_axis; ++i )
			{
				if( mm->axis[ i ].tag == Tag( 'w', 'd', 't', 'h' ) )
					wdthAxis = int( i );
				if( mm->axis[ i ].tag == Tag( 'w', 'g', 'h', 't' ) )
					wghtAxis = int( i );
			}
		}
		ApplyWidth( 100.f );
		// Hauteur de capitale de référence : le « H ».
		if( FT_Load_Char( face, 'H', FT_LOAD_RENDER | FT_LOAD_NO_HINTING ) == 0 && face->glyph->bitmap_top > 0 )
			capPx = float( face->glyph->bitmap_top );
		else
			capPx = kPixelSize * 0.7f;
		s = 21.f / capPx;
		return true;
	}

	void SetWidth( float largeurPercent ) override
	{
		const float w = wdthAxis >= 0 ? std::round( largeurPercent ) : 100.f;
		if( w != currentWidth )
			ApplyWidth( w );
	}

	float XScale( float largeurPercent ) const override
	{
		if( wdthAxis < 0 )
			return largeurPercent / 100.f;
		const float lo = float( mm->axis[ wdthAxis ].minimum ) / 65536.f, hi = float( mm->axis[ wdthAxis ].maximum ) / 65536.f;
		const float applied = std::clamp( largeurPercent, lo, hi );
		return largeurPercent / applied;// au-delà de l'axe, on complète par une échelle
	}

	FontMetrics Metrics() override
	{
		FontMetrics m;
		const float desc = -float( face->size->metrics.descender ) / 64.f;
		m.bottom         = 9.f + std::max( desc, capPx * 0.2f ) * s;
		const Glyph* sp  = GetGlyph( U' ' );
		m.space          = sp ? sp->R : 8.f;
		return m;
	}

	const Glyph* GetGlyph( char32_t cp ) override
	{
		const uint64_t key = ( uint64_t( currentWidth * 10.f ) << 32 ) | uint64_t( cp );
		auto it            = cache.find( key );
		if( it != cache.end() )
			return it->second.get();
		std::unique_ptr< Glyph > g;
		const FT_UInt gi = FT_Get_Char_Index( face, FT_ULong( cp ) );
		if( gi != 0 && FT_Load_Glyph( face, gi, FT_LOAD_RENDER | FT_LOAD_NO_HINTING ) == 0 )
		{
			const FT_GlyphSlot slot = face->glyph;
			const FT_Bitmap& bm     = slot->bitmap;
			g                       = std::make_unique< Glyph >();
			g->L                    = 0.f;
			g->R                    = float( slot->advance.x ) / 64.f * s;
			if( bm.rows > 0 && bm.width > 0 && bm.pixel_mode == FT_PIXEL_MODE_GRAY )
			{
				const auto paths = SkeletonizeCoverage( bm.buffer, int( bm.width ), int( bm.rows ), bm.pitch, kPad );
				std::vector< Stroke > st;
				for( const Polyline& p : paths )
				{
					Stroke o;
					for( const PtF& q : p )
					{
						const float gx = float( slot->bitmap_left ) + q.x;
						const float gy = q.y - float( slot->bitmap_top );// y vers le bas, 0 = ligne de base
						o.push_back( { gx * s, 9.f + gy * s } );
					}
					st.push_back( std::move( o ) );
				}
				g->st = OrderStrokes( std::move( st ) );
			}
		}
		const Glyph* p = g.get();
		cache.emplace( key, std::move( g ) );
		return p;
	}

private:
	void ApplyWidth( float w )
	{
		currentWidth = w;
		if( !mm )
			return;
		std::vector< FT_Fixed > coords( mm->num_axis );
		for( FT_UInt i = 0; i < mm->num_axis; ++i )
			coords[ i ] = mm->axis[ i ].def;
		if( wdthAxis >= 0 )
		{
			const FT_Var_Axis& ax = mm->axis[ wdthAxis ];
			coords[ wdthAxis ]     = std::clamp( FT_Fixed( w * 65536.f ), ax.minimum, ax.maximum );
		}
		if( wghtAxis >= 0 )
			coords[ wghtAxis ] = mm->axis[ wghtAxis ].minimum;// graisse la plus fine : squelette plus net
		FT_Set_Var_Design_Coordinates( face, mm->num_axis, coords.data() );
	}

	std::vector< unsigned char > data;
	FT_Library lib  = nullptr;
	FT_Face face    = nullptr;
	FT_MM_Var* mm   = nullptr;// libéré par FT_Done_MM_Var
	int wdthAxis    = -1;
	int wghtAxis    = -1;
	float currentWidth = -1.f;
	float capPx     = 150.f;
	float s         = 21.f / 150.f;
	std::unordered_map< uint64_t, std::unique_ptr< Glyph > > cache;
};

}// namespace

std::unique_ptr< GlyphSource > MakeSkeletonFont( std::vector< unsigned char > fileData, std::string& error )
{
	auto f = std::make_unique< SkeletonFont >();
	if( !f->Open( std::move( fileData ), error ) )
		return nullptr;
	return f;
}

}// namespace t2g
