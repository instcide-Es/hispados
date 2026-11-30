#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# multimedia/comun/hazlibs.sh hispa64|anfitrion - Hispa-64, multimedia: las
# bibliotecas de las imágenes del Mirador, Pintura y el Reproductor
# (comun/imagenes.c), un archivo cada vez, con nice, solo lo que ha cambiado:
#   libwebp 1.6.0        terceros/libwebp        (leer, escribir, animadas)
#   dav1d 1.5.4          terceros/dav1d          (AV1, en C)
#   libavif 1.4.2        terceros/libavif        (AVIF, con dav1d)
#   libde265 1.1.3       terceros/libde265       (HEVC, para HEIC: aparte, en
#                        libde265.so.0 y el ayudante DE265; ver abajo)
#   libjpeg-turbo 3.2.1  terceros/libjpeg-turbo  (JPEG; sin SIMD)
#   zlib 1.4             terceros/zlib           (para escribir PNG)
# hispa64: con el compilador cruzado (build/cruzado); las que ya ha hecho
# Ladybird (libs/hazimg.sh y libs/hazlibs.sh, en build/<nombre>-obj) se usan
# tal cual y no se tocan nunca; las que no estén, en build/mm-h64/.
# anfitrion: con el gcc del anfitrión (para las pruebas con ASan), en
# build/mm-anf/; JPEG y zlib, las del sistema (-ljpeg -lz).
# Las tres últimas líneas: «de265: DE265 libde265.so.0» (las rutas: van en la
# unidad, al lado de los programas), «inc: -I...» (las cabeceras) y «libs:
# ...» (lo que hay que enlazar; sin libde265). Sin «make -j».
set -e
MODO=${1:?uso: hazlibs.sh hispa64|anfitrion}
AQUI=$(cd "$(dirname "$0")" && pwd)
R=$(cd "$AQUI/../../../../.." && pwd)
B=$R/build
TE=$R/terceros
case $MODO in
  hispa64)
    CR=${HISPA64_CRUZADO:-$B/cruzado}
    CC=$CR/bin/x86_64-hispa64-musl-gcc; CXX=$CR/bin/x86_64-hispa64-musl-g++; AR=$CR/bin/x86_64-hispa64-musl-ar
    [ -x "$CC" ] || { echo "hazlibs.sh: sin el compilador cruzado" >&2; exit 1; }
    D=$B/mm-h64 ;;
  anfitrion)
    CC=gcc; CXX=g++; AR=ar
    D=$B/mm-anf ;;
  *) echo "uso: hazlibs.sh hispa64|anfitrion" >&2; exit 2 ;;
esac
ID=$("$CXX" --version | head -1)
COMUN="-O2 -fPIC -fno-stack-protector -w"
[ "$MODO" = anfitrion ] && COMUN="-O2 -g -fPIC -w"

# haz NOMBRE LIB LEEME OPCIONES_C OPCIONES_C++ ARCHIVO[@OPCIONES]...: deja en
# L_NOMBRE la biblioteca. En hispa64, si Ladybird ya ha hecho build/NOMBRE-obj/LIB,
# esa (sin tocarla). Si no, $D/NOMBRE/LIB (se rehace entera si cambian el
# LEEME, el compilador o la lista; si no, solo lo que ha cambiado)
haz() {
  local n=$1 nl=$2 leeme=$3 oc=$4 ox=$5; shift 5
  local o=$D/$n lib=$D/$n/$nl firma a f x ob cambio=0
  if [ "$MODO" = hispa64 ] && [ -f "$B/$n-obj/$nl" ]; then
    eval "L_$n=\$B/\$n-obj/\$nl"
    return 0
  fi
  eval "L_$n=\$lib"
  firma=$(printf '%s\n' "$COMUN" "$oc" "$ox" "$@" | sha256sum | cut -c1-16)
  if [ "$(cat "$o/.compilador" 2> /dev/null)" != "$ID" ] || [ "$(cat "$o/.mmfirma" 2> /dev/null)" != "$firma" ] || [ "$leeme" -nt "$lib" ]; then rm -rf "$o"; fi
  mkdir -p "$o"
  for a in "$@"; do
    f=${a%%@*}; x=""; [ "$f" != "$a" ] && x=$(echo "${a#*@}" | tr ',' ' ')
    ob=$o/$(basename "$(dirname "$f")")_$(basename "$f"); ob=${ob%.*}$(echo "$x" | tr -c 'A-Za-z0-9\n' '_').o
    if [ ! -f "$ob" ] || [ "$f" -nt "$ob" ]; then
      case $f in
        *.cc|*.cpp) nice "$CXX" $COMUN $ox $x -c "$f" -o "$ob" ;;
        *) nice "$CC" $COMUN $oc $x -c "$f" -o "$ob" ;;
      esac || { echo "hazlibs.sh: falla $f" >&2; exit 1; }
      cambio=1
    fi
  done
  if [ $cambio = 1 ] || [ ! -f "$lib" ]; then rm -f "$lib"; "$AR" rcs "$lib" "$o"/*.o; fi
  echo "$ID" > "$o/.compilador"; echo "$firma" > "$o/.mmfirma"
}

# ---- libwebp (lo mismo que libs/hazimg.sh: leer, escribir, demux y mux) ----
WB=$TE/libwebp
WD="dec/alpha_dec dec/buffer_dec dec/frame_dec dec/idec_dec dec/io_dec dec/quant_dec dec/tree_dec dec/vp8_dec dec/vp8l_dec dec/webp_dec
    dsp/alpha_processing dsp/cpu dsp/dec dsp/dec_clip_tables dsp/filters dsp/lossless dsp/rescaler dsp/upsampling dsp/yuv
    dsp/alpha_processing_sse2 dsp/dec_sse2 dsp/filters_sse2 dsp/lossless_sse2 dsp/rescaler_sse2 dsp/upsampling_sse2 dsp/yuv_sse2
    dsp/cost dsp/enc dsp/lossless_enc dsp/ssim dsp/cost_sse2 dsp/enc_sse2 dsp/lossless_enc_sse2 dsp/ssim_sse2
    utils/bit_reader_utils utils/color_cache_utils utils/filters_utils utils/huffman_utils utils/palette utils/quant_levels_dec_utils
    utils/rescaler_utils utils/random_utils utils/thread_utils utils/utils utils/bit_writer_utils utils/huffman_encode_utils utils/quant_levels_utils
    enc/alpha_enc enc/analysis_enc enc/backward_references_cost_enc enc/backward_references_enc enc/config_enc enc/cost_enc enc/filter_enc
    enc/frame_enc enc/histogram_enc enc/iterator_enc enc/near_lossless_enc enc/picture_enc enc/picture_csp_enc enc/picture_psnr_enc
    enc/picture_rescale_enc enc/picture_tools_enc enc/predictor_enc enc/quant_enc enc/syntax_enc enc/token_enc enc/tree_enc enc/vp8l_enc enc/webp_enc
    demux/anim_decode demux/demux mux/anim_encode mux/muxedit mux/muxinternal mux/muxread"
W41="alpha_processing_sse41 dec_sse41 lossless_sse41 upsampling_sse41 yuv_sse41 enc_sse41 lossless_enc_sse41"
# shellcheck disable=SC2046
haz libwebp libwebp.a "$WB/LEEME.txt" "-DHAVE_CONFIG_H -I$WB -pthread" "" \
  $(for f in $WD; do echo "$WB/src/$f.c"; done) $(for f in $W41; do echo "$WB/src/dsp/$f.c@-msse4.1"; done) \
  "$WB/src/dsp/lossless_avx2.c@-mavx2" "$WB/src/dsp/lossless_enc_avx2.c@-mavx2" \
  "$WB"/sharpyuv/sharpyuv_sse2.c "$WB"/sharpyuv/sharpyuv_cpu.c "$WB"/sharpyuv/sharpyuv_csp.c "$WB"/sharpyuv/sharpyuv_dsp.c "$WB"/sharpyuv/sharpyuv_gamma.c "$WB"/sharpyuv/sharpyuv.c
# ---- dav1d y libavif (lo mismo que libs/hazlibs.sh) ----
DV=$TE/dav1d
DVT=""
for f in "$DV"/src/*_tmpl.c; do DVT="$DVT $f@-DBITDEPTH=8 $f@-DBITDEPTH=16"; done
# shellcheck disable=SC2086
haz dav1d libdav1d.a "$DV/LEEME.txt" "-std=c99 -D_GNU_SOURCE -D_FILE_OFFSET_BITS=64 -I$DV/hispa64 -I$DV -I$DV/include -I$DV/include/dav1d" "" \
  $(for f in cdf cpu ctx data decode dequant_tables getbits intra_edge itx_1d lf_mask lib log mem msac obu pal picture qm ref refmvs scan tables thread_task warpmv wedge; do echo "$DV/src/$f.c"; done) $DVT
AV=$TE/libavif
haz avif libavif.a "$AV/LEEME.txt" "-std=c11 -D_GNU_SOURCE -DAVIF_CODEC_DAV1D=1 -I$AV/include -I$DV/include -I$AV/third_party/libyuv/include" "" "$AV"/src/*.c \
  "$AV"/third_party/libyuv/source/*.c
# ---- libde265 (C++17; SSE4.1 y AVX2 elegidos al arrancar) ----
DE=$TE/libde265/libde265
DEF="-std=c++17 -DHAVE_SSE4_1=1 -DHAVE_STDINT_H=1 -DHAVE_MALLOC_H=1 -DHAVE_POSIX_MEMALIGN=1 -DHAVE_AVX2=1 -I$TE/libde265 -I$DE -pthread"
# shellcheck disable=SC2046
haz de265 libde265.a "$TE/libde265/LEEME.txt" "" "$DEF" \
  $(for f in alloc_pool bitstream cabac contextmodel de265 deblock decctx dpb fallback-dct fallback-deblk fallback-intrapred fallback-motion fallback \
       image-io image intrapred md5 motion nal-parser nal pps quality refpic sao scan sei slice sps threads transform util visualize vps vui; do echo "$DE/$f.cc"; done) \
  "$DE/x86/sse.cc" "$DE/x86/sse-motion.cc@-msse4.1" "$DE/x86/sse-dct.cc@-msse4.1" "$DE/x86/sse-intrapred.cc@-msse4.1" "$DE/x86/sse-deblk.cc@-msse4.1" \
  "$DE/x86/transform-avx2.cc@-mavx2"
# [licencia] libde265 NO va dentro de nuestros programas: como biblioteca
# compartida (libde265.so.0, sustituible: lo que pide la LGPL-3.0) y el
# ayudante DE265 (de265ayuda.c, enlazado con ella), al que heif.c le habla
# por un socket. Así el Mirador, Pintura y el Reproductor siguen siendo
# GPL-2.0 o posterior. (libstdc++, dentro de la .so: solo pide la de C)
DO=$(dirname "$L_de265")
if [ ! -f "$DO/libde265.so.0" ] || [ "$L_de265" -nt "$DO/libde265.so.0" ]; then
  nice "$CXX" -shared -o "$DO/libde265.so.0" -Wl,-soname,libde265.so.0 -Wl,--whole-archive "$L_de265" -Wl,--no-whole-archive \
    -static-libstdc++ -static-libgcc -pthread || { echo "hazlibs.sh: no se hace libde265.so.0" >&2; exit 1; }
fi
if [ ! -f "$DO/DE265" ] || [ "$DO/libde265.so.0" -nt "$DO/DE265" ] || [ "$AQUI/de265ayuda.c" -nt "$DO/DE265" ]; then
  RP=""; [ "$MODO" = anfitrion ] && RP="-Wl,-rpath,$DO"
  # shellcheck disable=SC2086
  nice "$CC" -O2 -Wall -o "$DO/DE265" "$AQUI/de265ayuda.c" -I"$TE/libde265" "$DO/libde265.so.0" $RP || { echo "hazlibs.sh: no se hace DE265" >&2; exit 1; }
fi
echo "de265: $DO/DE265 $DO/libde265.so.0"
INC="-I$WB/src -I$AV/include -I$DV/include -I$TE/libde265 -I$TE/stb"
if [ "$MODO" = hispa64 ]; then
  # ---- libjpeg-turbo y zlib (lo mismo que libs/hazimg.sh) ----
  Z=$TE/zlib
  haz zlib libz.a "$Z/LEEME.txt" "-DHAVE_UNISTD_H -DHAVE_STDARG_H" "" \
    $(for f in adler32 compress crc32 deflate gzclose gzlib gzread gzwrite infback inffast inflate inftrees trees uncompr zutil; do echo "$Z/$f.c"; done)
  J=$TE/libjpeg-turbo
  JW="jcapistd-8 jcapistd-12 jcapistd-16 jccoefct-8 jccoefct-12 jccolor-8 jccolor-12 jccolor-16 jcdctmgr-8 jcdctmgr-12 jcdiffct-8 jcdiffct-12 jcdiffct-16
      jclossls-8 jclossls-12 jclossls-16 jcmainct-8 jcmainct-12 jcmainct-16 jcprepct-8 jcprepct-12 jcprepct-16 jcsample-8 jcsample-12 jcsample-16
      jdapistd-8 jdapistd-12 jdapistd-16 jdcoefct-8 jdcoefct-12 jdcolor-8 jdcolor-12 jdcolor-16 jddctmgr-8 jddctmgr-12 jddiffct-8 jddiffct-12 jddiffct-16
      jdlossls-8 jdlossls-12 jdlossls-16 jdmainct-8 jdmainct-12 jdmainct-16 jdmerge-8 jdmerge-12 jdpostct-8 jdpostct-12 jdpostct-16
      jdsample-8 jdsample-12 jdsample-16 jfdctfst-8 jfdctfst-12 jfdctint-8 jfdctint-12 jidctflt-8 jidctflt-12 jidctfst-8 jidctfst-12
      jidctint-8 jidctint-12 jidctred-8 jidctred-12 jquant1-8 jquant1-12 jquant2-8 jquant2-12 jutils-8 jutils-12 jutils-16"
  JS="jcapimin jchuff jcicc jcinit jclhuff jcmarker jcmaster jcomapi jcparam jcphuff jctrans jdapimin jdatadst jdatasrc jdhuff jdicc jdinput
      jdlhuff jdmarker jdmaster jdphuff jdtrans jerror jfdctflt jmemmgr jmemnobs jpeg_nbits jaricom jcarith jdarith"
  # shellcheck disable=SC2046
  haz libjpeg libjpeg.a "$J/LEEME.txt" "-I$J/config -I$J/src" "" $(for f in $JS; do echo "$J/src/$f.c"; done) $(for f in $JW; do echo "$J/src/wrapper/$f.c"; done)
  INC="$INC -I$Z -I$J/src -I$J/config"
  echo "inc: $INC"
  echo "libs: $L_libwebp $L_avif $L_dav1d $L_libjpeg $L_zlib -lm -pthread"
else
  echo "inc: $INC"
  echo "libs: $L_libwebp $L_avif $L_dav1d -ljpeg -lz -lm -pthread"
fi
