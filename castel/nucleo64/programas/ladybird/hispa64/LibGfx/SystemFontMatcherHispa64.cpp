/*
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * hispa64/LibGfx/SystemFontMatcherHispa64.cpp - Hispa-64, etapa 10 g
 * (docs/64/HISPA-64.md, sección 24): el buscador de letras del sistema de
 * LibGfx para Hispa-64, en vez de SystemFontMatcherNone.cpp (el de Ladybird
 * sin fontconfig, que no sabe ninguna). Ladybird carga todas las letras de
 * las carpetas de datos (XDG_DATA_DIRS/fonts), pero las familias genéricas
 * (sans-serif, serif, monospace) las busca en una lista de nombres (Arial,
 * Helvetica, Times...) en la que no está DejaVu Sans, y sin ninguna de ellas
 * WebContent se para al empezar (StyleComputer: la letra por omisión, nula).
 * Aquí, cada familia genérica es una DejaVu (las que lleva Hispa-64,
 * terceros/dejavu): sans-serif y las demás de letra de palo, «DejaVu Sans»;
 * serif y math, «DejaVu Serif»; monospace, «DejaVu Sans Mono». Si no está,
 * FontPlugin sigue con su lista. Sin buscar por familia fuera de lo cargado.
 *
 * [0.15] La letra de reserva por carácter (match_code_point: lo que hace
 * fontconfig en Linux): cuando ninguna letra de la página tiene un carácter
 * (los emoji: 🎭, 👋 de ClicGest salían como un cuadrado), Noto Emoji
 * (monocroma, OFL 1.1: terceros/noto-emoji), y si tampoco, la DejaVu Sans
 * (por si la página pide solo letras que Hispa-64 no tiene). Noto Emoji es
 * la de los recursos de Ladybird (Base/res/fonts, en /tmp/web/share/Lagom/
 * fonts con su licencia al lado: hazweb.sh), sin otra copia; se busca ahí
 * (resource://fonts) y en las carpetas de letras (XDG_DATA_DIRS/fonts), y
 * solo se da si de verdad tiene ese carácter.
 */
#include <AK/ByteString.h>
#include <AK/StringView.h>
#include <LibCore/Resource.h>
#include <LibGfx/Font/FontDatabase.h>
#include <LibGfx/Font/SystemFontMatcher.h>

namespace Gfx::SystemFontMatcher {

Optional<SystemFontMatch> match_family_style(StringView, u16, u16, u8)
{
    return {};
}

// la letra de reserva «nombre» (el archivo, en alguna carpeta de letras), si se carga
static Optional<SystemFontFile> busca_letra(StringView nombre)
{
    // los recursos de Ladybird (resource://fonts)
    if (auto recurso = Core::Resource::load_from_uri(ByteString::formatted("resource://fonts/{}", nombre)); !recurso.is_error() && recurso.value()->is_file()) {
        if (auto archivo = loadable_file(recurso.value()->filesystem_path(), 0); archivo.has_value())
            return archivo;
    }
    // las carpetas de letras, y donde deja los recursos MWEB --prepara
    Vector<String> carpetas;
    if (auto de_ladybird = FontDatabase::font_directories(); !de_ladybird.is_error())
        carpetas = de_ladybird.release_value();
    carpetas.append("/tmp/web/share/Lagom/fonts"_string);
    for (auto const& carpeta : carpetas) {
        auto ruta = ByteString::formatted("{}/{}", carpeta, nombre);
        if (auto archivo = loadable_file(ruta, 0); archivo.has_value())
            return archivo;
    }
    return {};
}

// (se buscan una vez: lo de C++ con las variables estáticas ya es seguro entre hilos)
static Optional<SystemFontFile> const& letra_emoji()
{
    static Optional<SystemFontFile> const letra = busca_letra("NotoEmoji.ttf"sv);
    return letra;
}

static Optional<SystemFontFile> const& letra_texto()
{
    static Optional<SystemFontFile> const letra = busca_letra("SANS.TTF"sv);
    return letra;
}

static bool lo_tiene(Optional<SystemFontFile> const& archivo, u32 code_point)
{
    if (!archivo.has_value())
        return false;
    auto letra = load(*archivo);
    if (letra.is_error())
        return false;
    return letra.value()->glyph_id_for_code_point(code_point) != 0;
}

Optional<SystemFontMatch> match_code_point(u32 code_point, u16, u16, u8, bool)
{
    if (lo_tiene(letra_emoji(), code_point))
        return SystemFontMatch { *letra_emoji() };
    if (lo_tiene(letra_texto(), code_point))
        return SystemFontMatch { *letra_texto() };
    return {};
}

Optional<FlyString> resolve_generic_family(StringView family, u16, u8)
{
    if (family.equals_ignoring_ascii_case("monospace"sv) || family.equals_ignoring_ascii_case("ui-monospace"sv))
        return "DejaVu Sans Mono"_fly_string;
    if (family.equals_ignoring_ascii_case("serif"sv) || family.equals_ignoring_ascii_case("ui-serif"sv) || family.equals_ignoring_ascii_case("math"sv))
        return "DejaVu Serif"_fly_string;
    return "DejaVu Sans"_fly_string;
}

}
