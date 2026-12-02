#pragma once
#include <string>

namespace t2g
{
constexpr size_t kMaxChars = 40;

// UTF-8 -> points de code, typographie ramenée à ce que les polices savent tracer
// (apostrophes et guillemets droits, tirets simples), espaces fusionnés, 40 caractères au plus.
// Un octet UTF-8 invalide est lu comme du Latin-1 (cas d'un hôte qui n'enverrait pas d'UTF-8).
std::u32string NormalizeText( const std::string& utf8 );

std::string ToUtf8( const std::u32string& s );

}// namespace t2g
