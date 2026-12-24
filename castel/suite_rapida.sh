#!/bin/bash
# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# suite_rapida.sh - la suite rápida de Hispa-Pentium: TODA la batería
# (castel/pruebas.sh) partida en sus partes («SOLO=…»), en la RAM del PC de
# Albinyana (/mnt/castelpc, un tmpfs), en N carriles a la vez, y al final UNA
# línea:
#
#   SUITE: Hispa-Pentium <commit> · N carriles · X min · P/T partes · B bien, M mal · VERDE|ROJO|INCOMPLETA
#
# Uso (desde el VPS o desde el propio PC, una sola orden):
#
#   castel/suite_rapida.sh [opciones] [PARTE...]
#
#   sin PARTE: todas (las que salen de pruebas.sh: 16, 8, 06, 07, castel32,
#   castel64 y cada una de las de la 0.8: caliente, paquetes, red...).
#
#   -j N         carriles (partes a la vez). Por omisión 12, y menos si el PC
#                ya está cargado (se mira antes de empezar y se dice).
#   -r REF       el commit que se prueba (por omisión HEAD). Se lleva el árbol
#                EXACTO de ese commit (git archive): lo que no esté en él
#                (cambios sin guardar) no cuenta.
#   --sin-repetir  no repite las que fallan (por omisión, se repiten una vez,
#                en cuanto la primera vuelta deja sitio y de 4 en 4 como mucho:
#                las que pasan a la segunda son FRÁGILES y salen aparte).
#   --solo-fallidas  repite solo las que fallaron en la última corrida de este
#                mismo commit (build/suite-rapida/<commit>/), sin las demás.
#   --sin-memoria  sin la memoria de NASM (suite_rapida_nasm.sh): como lo
#                lanzaban los agentes, para comparar tiempos.
#   --alfabetico   las partes en orden alfabético (sin ordenar por lo que
#                tardaron la otra vez), para comparar tiempos.
#   --sin LISTA  todas menos esas (p. ej. --sin 16: la 16, Castel de 16 bits
#                en Hispa-8086 sin KVM, tarda más de dos horas ella sola y marca
#                lo que dura la suite). La línea final lo dice («sin: 16»).
#   --conserva   no borra la carpeta del PC al acabar (para mirar algo; dice
#                cuál es y hay que borrarla a mano).
#
# Variables: PLAZO_MAX (segundos; 7200 por omisión) y PLAZO_MIN (1200): cada
# parte tiene de plazo el triple de lo que tardó la otra vez, entre esos dos,
# y nunca menos del doble de la otra vez (las que no se conocen, PLAZO_MAX).
# PESADAS: las partes que llenan mucha RAM
# (discos de varios GB en el tmpfs, máquinas de 8 GB) y van de una en una
# (por omisión «pae memoria grandes ntfsexfat ntfsescritura»). DEST, PORT y
# KEY: el PC (carlos@100.112.44.3, 2222, la llave de Albinyana). DONDE=pc o
# DONDE=aqui (si no se dice: «aqui» si este equipo tiene /mnt/castelpc).
# SUITE_RAPIDA_RAIZ: el tmpfs (por omisión /mnt/castelpc; solo letras, números,
# «_», «.» y «-» en cada trozo, sin «..»: lo usan las pruebas del propio lanzador,
# castel/suite_rapida_pruebas.sh, con una raíz de mentira).
#
# Lo que deja: build/suite-rapida/<commit>/informe.txt (cada parte con su
# estado y su tiempo; las líneas FAIL de las que fallan) y los registros de
# cada parte; y pone al día castel/suite_rapida_tiempos.txt (para ordenar la
# próxima vez: las largas primero). Qué partes «no se pueden» en el PC (y por
# qué) está en castel/suite_rapida_entorno.txt.
#
# Código de salida: 0 VERDE, 1 ROJO (alguna parte falla también a la
# segunda), 2 INCOMPLETA (alguna no acabó en su plazo o no llegó a correr),
# 3 no se ha podido ni empezar (el PC, el tmpfs, el sitio, la RAM).
#
# Cuidado con el PC (lo comparten otros agentes): todo va en una carpeta
# propia /mnt/castelpc/suite-rapida-<hora>, que se borra siempre al
# acabar (también si falla o se para con Ctrl+C); solo se paran los procesos
# de la suite (las sesiones que abren sus partes, lo que cuelga de ella, lo que
# trabaja dentro de su carpeta: mire «mata»), nunca los antepasados de quien
# para ni el 1; no se instala nada.
set -u
# bash lee el guion a trozos mientras corre: si alguien lo cambia (git checkout,
# un arreglo) a mitad de una corrida de horas, la corrida se tuerce. El
# lanzador corre una copia y deja libre el de verdad
if [ -z "${SUITE_RAPIDA_YO:-}" ] && [ "${1:-}" != parte ] && [ "${1:-}" != corre ] && [ "${1:-}" != mata ]; then
  copia=$(mktemp "${TMPDIR:-/tmp}/suite_rapida.XXXXXX") && cp "$0" "$copia" || exit 3
  SUITE_RAPIDA_YO=$(readlink -f "$0") SUITE_RAPIDA_COPIA=$copia exec bash "$copia" "$@"
fi
YO=${SUITE_RAPIDA_YO:-$(readlink -f "$0")}
AQUI=$(dirname "$YO")
[ -n "${SUITE_RAPIDA_COPIA:-}" ] && trap 'rm -f "$SUITE_RAPIDA_COPIA"' EXIT

# ----------------------------------------------------------------- en el PC
# (lo que sigue corre en el PC: el lanzador se copia a la carpeta como
# corredor.sh y se llama con una de estas órdenes)

# (SR-1) ¿es $1 una carpeta de la suite? Solo <raíz>/suite-rapida-<letras,
# números y «-»>; con $2=parte, también <eso>/<número> (la carpeta de una
# parte). Nada de «..», espacios, comodines ni nada raro: lo que pasa por aquí
# lo borra root. Todo lo que borra o para mira esto antes.
carpeta_buena() {
  local r=${SUITE_RAPIDA_RAIZ:-/mnt/castelpc} c=${1:-} resto
  [[ $r =~ ^(/[A-Za-z0-9_][A-Za-z0-9_.-]*)+$ ]] || return 1
  case $c in "$r"/suite-rapida-?*) ;; *) return 1 ;; esac
  resto=${c#"$r"/suite-rapida-}
  if [ "${2:-}" = parte ]; then [[ $resto =~ ^[A-Za-z0-9-]+(/[0-9]+)?$ ]]; else [[ $resto =~ ^[A-Za-z0-9-]+$ ]]; fi
}

# (SR-5) lo que se apunta en $R/pids/: «número arranque», el arranque (campo 22
# de /proc/N/stat) para saber luego si ese número sigue siendo el mismo
# proceso. APUNTA: la sesión de quien lo corre (y el arranque de su líder);
# APUNTA_YO: el proceso $1. (Son textos para «bash -c»: van también a sudo.)
APUNTA='( p=$(ps -o sid= -p $$ | tr -d " "); s=$(cat /proc/$p/stat); s=${s##*) }; set -- $s; echo "$p ${20}" )'
APUNTA_YO='p=$1; s=$(cat /proc/$p/stat); s=${s##*) }; set -- $s; echo "$p ${20}"'

# borrar una carpeta de la suite, como root: solo si es buena, sin salir de su
# sistema de archivos (si una parte dejó algo montado dentro, eso no se toca)
borra() {
  carpeta_buena "${1:-}" parte || { echo "borra: carpeta rara «${1:-}»: no borro nada" >&2; return 1; }
  [ -L "$1" ] && { echo "borra: «$1» es un enlace: no borro nada" >&2; return 1; }
  sudo -n rm -rf --one-file-system -- "$1"
}

# (SR-2) parar lo de la carpeta $1 (la de la suite o la de una parte). Qué se
# para, por orden de confianza:
#   1) lo de las SESIONES que abrieron las partes y el núcleo de antes: cada una
#      arranca con setsid y apunta su sesión en $R/pids/<parte> (pids/pre);
#   2) lo que cuelga (hijos, nietos…) del «corre» apuntado en $R/pids/corre,
#      si de verdad es ese «corredor.sh corre $R» (no un número reutilizado);
#   3) por si algo se escapó de su sesión: lo que tiene su directorio de
#      trabajo dentro de la carpeta, y los qemu-system que la nombran.
# 1 y 2 solo si son del usuario de las partes (root, con sudo). TERM dos veces
# a todo eso; KILL, solo a 1 y 2 (lo suyo). Nunca este proceso, sus
# antepasados, su sesión, ni el 1. Lo que solo MIRA la carpeta (un «tail -f» de
# un registro, un editor, un grep: la nombran en su línea de órdenes, pero ni
# son de sus sesiones ni cuelgan de ella ni trabajan dentro) no se toca.
mata() {
  local R=${1:-} padre fich
  carpeta_buena "$R" parte || { echo "mata: carpeta rara «$R»: no toco nada" >&2; return 1; }
  if carpeta_buena "$R"; then padre=$R; fich="$R/pids/*"; else padre=${R%/*}; fich="$padre/pids/${R##*/}"; fi
  sudo -n R="$R" PADRE="$padre" FICH="$fich" bash -c '
    yo=$(id -u)
    campos() { local s; s=$(cat /proc/$1/stat 2> /dev/null) || return 1; s=${s##*) }; set -- $s; echo "$2 $4"; }   # ppid sesión
    arranque() { local s; s=$(cat /proc/$1/stat 2> /dev/null) || return 1; s=${s##*) }; set -- $s; echo "${20}"; }
    # los apuntados, «número arranque» (los nombres de $FICH no llevan nada
    # raro: la carpeta se ha comprobado). (SR-5) El número solo vale si su
    # proceso tiene aún el mismo arranque (campo 22 de /proc/N/stat): si es
    # otro, el número se ha reutilizado y ese proceso, y su sesión, son de otro.
    # Si el líder de una sesión ya no está, el número no se puede reutilizar
    # mientras quede alguien en ella: los que queden son de la parte.
    sids=" "; raiz=
    for f in $FICH; do
      [ -f "$f" ] && [ ! -L "$f" ] || continue
      n= a=; read -r n a _ < "$f" 2> /dev/null
      [[ ${n:-} =~ ^[0-9]+$ && ${a:-} =~ ^[0-9]+$ ]] && [ "$n" -gt 1 ] || continue
      if [ -e /proc/$n ]; then [ "$(arranque $n)" = "$a" ] || continue; fi
      if [ "${f##*/}" = corre ]; then
        case "$(tr "\0" " " 2> /dev/null < /proc/$n/cmdline) " in *"corredor.sh corre $PADRE "*) raiz=$n ;; esac
      else sids="$sids$n "; fi
    done
    # nunca: este, sus antepasados ni sus sesiones, ni el 1
    no=" 1 "; p=$$
    while [ -n "$p" ] && [ "$p" -gt 1 ]; do
      c=$(campos $p) || break
      no="$no$p "; sids=${sids// ${c#* } / }; p=${c% *}
    done
    for vuelta in 1 2 3 4; do
      fuertes=; flojos=; padres=" "
      declare -A hijo_de=()
      for d in /proc/[0-9]*; do
        n=${d#/proc/}
        case "$no" in *" $n "*) continue ;; esac
        c=$(campos $n) || continue
        hijo_de[$n]=${c% *}
        u=$(stat -c %u $d 2> /dev/null)
        if [ "$u" = "$yo" ]; then case "$sids" in *" ${c#* } "*) fuertes="$fuertes $n"; continue ;; esac; fi
        cwd=$(readlink $d/cwd 2> /dev/null)
        case "$cwd/" in "$R"/*) flojos="$flojos $n"; continue ;; esac
        case "$(cat $d/comm 2> /dev/null)" in qemu-system*)
          case "$(tr "\0" " " 2> /dev/null < $d/cmdline) " in *"$R/"*|*"$R "*) flojos="$flojos $n" ;; esac ;;
        esac
      done
      # 2) lo que cuelga del corre (de cualquier profundidad)
      if [ -n "$raiz" ]; then
        cola=" $raiz "; otra=1
        while [ $otra = 1 ]; do
          otra=0
          for n in "${!hijo_de[@]}"; do
            case "$cola" in *" $n "*) continue ;; esac
            case "$cola" in *" ${hijo_de[$n]} "*) cola="$cola$n "; otra=1 ;; esac
          done
        done
        for n in $cola; do
          case "$no" in *" $n "*) continue ;; esac
          [ "$(stat -c %u /proc/$n 2> /dev/null)" = "$yo" ] && fuertes="$fuertes $n"
        done
      fi
      unset hijo_de
      [ -n "$fuertes$flojos" ] || break
      if [ $vuelta -lt 3 ]; then kill -TERM $fuertes $flojos 2> /dev/null; sleep 2
      else [ -n "$fuertes" ] || break; kill -KILL $fuertes 2> /dev/null; sleep 1; fi
    done
    true'
}

# estado del PC: el tmpfs, el sitio, la RAM, la carga, los hilos, los QEMU
estado_pc() {
  local raiz=$1
  echo "TMPFS=$(findmnt -n -o FSTYPE --target "$raiz" 2> /dev/null)"
  echo "MONTADO=$(mountpoint -q "$raiz" && echo si || echo no)"
  echo "LIBRE_MB=$(df -Pm "$raiz" 2> /dev/null | awk 'NR==2 {print $4}')"
  echo "MEM_MB=$(awk '/^MemAvailable:/ {print int($2/1024)}' /proc/meminfo)"
  echo "CARGA=$(cut -d' ' -f1 /proc/loadavg)"
  echo "HILOS=$(nproc)"
  echo "QEMUS=$(pgrep -c qemu-system || true)"
  echo "SUDO=$(sudo -n true 2> /dev/null && echo si || echo no)"
  local falta=
  for h in qemu-system-i386 qemu-system-x86_64 nasm python3 mtools mkfs.fat xorriso grub-mkrescue flock timeout setsid; do
    command -v $h > /dev/null || PATH=$PATH:/usr/sbin:/sbin command -v $h > /dev/null || falta="$falta $h"
  done
  echo "FALTA=${falta# }"
}

# las carpetas de suite rápida que se quedaron (un lanzador muerto sin poder
# limpiar): de más de 12 horas, con su marca, y sin ningún proceso que las use
viejas() {
  local d
  for d in "${SUITE_RAPIDA_RAIZ:-/mnt/castelpc}"/suite-rapida-*; do
    carpeta_buena "$d" || continue
    # (SR-3) una carpeta de verdad, no un enlace (que podría llevar a otro
    # sitio), y su marca, un archivo de verdad
    [ -d "$d" ] && [ ! -L "$d" ] || continue
    [ -f "$d/.suite-rapida" ] && [ ! -L "$d/.suite-rapida" ] || continue
    [ -n "$(find "$d/.suite-rapida" -mmin +720 2> /dev/null)" ] || continue
    if sudo -n R="$d" bash -c 'for p in /proc/[0-9]*; do case "$(readlink $p/cwd 2>/dev/null)/" in "$R"/*) exit 0 ;; esac; done; exit 1'; then continue; fi
    echo "  (se borra una carpeta de suite rápida que se quedó: $d)"
    borra "$d"
  done
}

# una parte: en su copia del árbol y con su TMPDIR (no se pisan), con su plazo.
# Las rutas, cortas a propósito ($R/<número>/t): hay pruebas que no aguantan
# rutas largas (los enchufes de OpenSSH, ControlPath, tienen un tope de ~104
# letras; y CASTEL64 no escribe su salida si la ruta pasa de 79, 23/12/2026)
parte() {
  local R=${1:-} I=${2:-} P=${3:-} PLAZO=${4:-} PES=${5:-} K=${6:-} d ini fin rc res
  # (todo lo que llega, comprobado: va a rutas que root borra)
  carpeta_buena "$R" && [[ $I =~ ^[12]$ && $P =~ ^[a-z0-9]+$ && $PLAZO =~ ^[0-9]+$ && $PES =~ ^[01]$ && $K =~ ^[0-9]+$ ]] || \
    { echo "parte: argumentos raros («$R» «$I» «$P» «$PLAZO» «$PES» «$K»): no hago nada" >&2; return 1; }
  d=$R/$K
  cp -a "$R/base" "$d" && mkdir -p "$d/t" && echo "$P" > "$d/.parte" || { echo "1 0 0 0 copia" > "$R/res/$P.$I.rc"; return; }
  if [ "$PES" = 1 ]; then exec 8> "$R/pesada.lock"; flock 8; fi    # las pesadas, de una en una
  ini=$(date +%s)
  # lo que escribe, tal cual (.log) y con el segundo en que lo escribe (.tlog:
  # para ver dónde se va el tiempo dentro de cada parte)
  # ($MEMORIA_NASM va sin comillas a propósito: son varias «VAR=valor»; sus
  # rutas son de $R, que ya se ha comprobado: sin espacios)
  # (SR-2) en su propia sesión (setsid), que apunta en $R/pids/$K desde dentro
  # (ya como root: si sudo abre otra sesión para la orden, use_pty, es esa),
  # con el arranque de su líder (SR-5: mire «mata»)
  ( cd "$d/castel" && exec setsid -w sudo -n env $MEMORIA_NASM TMPDIR="$d/t" TZ=UTC PATH="$R/bin:$PATH:/usr/sbin:/sbin" \
      SOLO="$P" SUITE_RAPIDA_SESION="$R/pids/$K" \
      bash -c "$APUNTA"' > "$SUITE_RAPIDA_SESION"; exec timeout -k 30 "$1" ./pruebas.sh' _ "$PLAZO" ) > "$R/res/$P.$I.log" 2>&1 < /dev/null &
  # (TUBERÍA) la salida va a un ARCHIVO, no a una tubería: si la parte deja algo
  # en segundo plano con la salida abierta, con una tubería «parte» esperaba a
  # que la cerrara (y el plazo no lo salvaba: timeout ya había acabado). El
  # .tlog lo saca un «tail» del archivo, que acaba cuando acaba la parte
  # (--pid), quede quien quede escribiendo; lo que quede, lo para «mata».
  local pp=$! tp
  { SECONDS=0
    tail -n +1 -F --pid=$pp "$R/res/$P.$I.log" 2> /dev/null | while IFS= read -r l || [ -n "$l" ]; do printf '%d %s\n' $SECONDS "$l"; done > "$R/res/$P.$I.tlog"; } &
  tp=$!
  wait $pp; rc=$?
  wait $tp
  fin=$(date +%s)
  [ "$PES" = 1 ] && exec 8>&-
  echo "$rc $((fin - ini)) $ini $fin" > "$R/res/$P.$I.rc"
  # lo que la parte haya dejado en marcha (la que se pasa de plazo, un QEMU; o un
  # servidor que se fue al fondo): lo de SU sesión y SU copia, fuera; y su
  # apunte, en cuanto está parada (SR-5: un apunte viejo no debe quedarse)
  mata "$d"
  rm -f "$R/pids/$K"
  borra "$d"
  res=$(grep -a -E '^== [0-9]+ bien, [0-9]+ mal ==$' "$R/res/$P.$I.log" | tail -1)
  case $rc in 124|137) res="NO ACABÓ (plazo de $PLAZO s)" ;; esac
  printf '  %s  %-14s %5d s  %s%s\n' "$(date +%H:%M)" "$P" $((fin - ini)) "${res:-sin resumen (código $rc)}" "$( [ "$I" = 2 ] && echo '  (2.ª vez)')"
}

# (REPETIR) las que fallan (o no acaban) se repiten una vez, en cuanto hay
# sitio: con la primera vuelta ya en sus últimas (menos de la mitad de los
# carriles ocupados, que es cuando la máquina está más tranquila) y de 4 en 4
# como mucho. Las que pasan a la segunda son FRÁGILES. Así la repetición de
# una parte larga no espera a que acabe la más larga de todas (la 16).
repetidor() {
  local R=$1 N=$2 xa=$3 vistas=" " cola=() hijos=() k=1000 p f linea primeros vivos h
  while :; do
    for f in "$R"/res/*.1.rc; do
      [ -f "$f" ] || continue
      p=$(basename "$f" .1.rc)
      case "$vistas" in *" $p "*) continue ;; esac
      vistas="$vistas$p "
      if [ -n "$(python3 -I "$R/informe.py" repetir --res "$R/res" --entorno "$R/entorno.txt" --plan "$R/plan.1" --parte "$p")" ]; then
        cola+=("$p")
      fi
    done
    vivos=0
    for h in "${hijos[@]}"; do kill -0 "$h" 2> /dev/null && vivos=$((vivos + 1)); done
    primeros=$(ls -d "$R"/[0-9] "$R"/[0-9][0-9] "$R"/[0-9][0-9][0-9] 2> /dev/null | wc -l)
    if [ ${#cola[@]} -gt 0 ] && [ $vivos -lt 4 ] && { ! kill -0 $xa 2> /dev/null || [ $primeros -lt $(( (N + 1) / 2 )) ]; }; then
      p=${cola[0]}; cola=("${cola[@]:1}")
      linea=$(grep -m 1 "^$p " "$R/plan.1")
      k=$((k + 1))
      echo "  (repito $p, que ha fallado o no ha acabado)"
      bash "$R/corredor.sh" parte "$R" 2 $linea $k &    # ($linea, sin comillas: son «parte plazo pesada»)
      hijos+=($!)
      sleep 2
      continue
    fi
    if ! kill -0 $xa 2> /dev/null && [ ${#cola[@]} = 0 ] && [ $vivos = 0 ]; then
      # ¿queda alguna de la primera vuelta sin mirar? (la última acaba a la vez que xargs)
      local quedan=0
      for f in "$R"/res/*.1.rc; do [ -f "$f" ] || continue; case "$vistas" in *" $(basename "$f" .1.rc) "*) ;; *) quedan=1 ;; esac; done
      [ $quedan = 0 ] && break
    fi
    sleep 10
  done
}

# las partes del plan $R/plan.$I («parte plazo pesada» por línea, las largas
# primero), de N en N; cada una en $R/<número> (las repetidas, 1001, 1002...)
corre() {
  local R=${1:-} N=${2:-} I=${3:-} yo=$$ pico=0 vigia
  carpeta_buena "$R" && [[ $N =~ ^[0-9]+$ && $I =~ ^[12]$ ]] || { echo "corre: argumentos raros («$R» «$N» «$I»): no hago nada" >&2; exit 3; }
  cd "$R" || exit 3
  mkdir -p res pids
  bash -c "$APUNTA_YO" _ $$ > pids/corre    # (SR-2: lo que cuelgue de aquí es de la suite; con su arranque, SR-5)
  MEMORIA_NASM=
  local NREAL VER NUCLEO=${SUITE_RAPIDA_NUCLEO:-nucleo32/semilla.cas}
  [[ $NUCLEO =~ ^[A-Za-z0-9_][A-Za-z0-9_/-]*\.cas$ && $NUCLEO != *"/.."* ]] || { echo "corre: núcleo raro «$NUCLEO»" >&2; exit 3; }
  if [ -x "$R/bin/nasm" ]; then
    NREAL=$(command -v nasm); VER=$(nasm -v | tr -c 'A-Za-z0-9.\n' _)
    MEMORIA_NASM="NASM_MEMORIA=$R/nasm NASM_TRAZA=$R/res/nasm.traza NASM_REAL=$NREAL NASM_VERSION_MEMORIA=$VER"
    [[ ${SUITE_RAPIDA_NASM_MINIMO:-} =~ ^[0-9]+$ ]] && MEMORIA_NASM="$MEMORIA_NASM NASM_MINIMO=$SUITE_RAPIDA_NASM_MINIMO"
  fi
  export MEMORIA_NASM
  # si se corta la conexión (el lanzador ya no lee) o lo paran: todo lo de esta carpeta, fuera
  trap 'trap - PIPE HUP INT TERM; mata "$R"; [ -f "$R/.conserva" ] || borra "$R"; exit 4' PIPE HUP INT TERM
  # el vigía: cada minuto dice cómo va (si ya no puede escribir, la conexión se ha cortado)
  ( trap '' PIPE
    while sleep 60; do
      u=$(df -Pm "$R" | awk 'NR==2 {print $3}')
      [ "$u" -gt "$(cat "$R/res/pico" 2> /dev/null || echo 0)" ] && echo "$u" > "$R/res/pico"
      [ $(( $(date +%s) % 300 )) -lt 60 ] || continue
      v=$(cat "$R"/[0-9]*/.parte 2> /dev/null | tr '\n' ' '); [ -n "$v" ] || { [ -f "$R/pids/pre" ] && v="el núcleo, ensamblado de verdad para comparar "; }
      echo "  · $(date +%H:%M) en marcha: $v(carga $(cut -d' ' -f1 /proc/loadavg))" || { kill -HUP $yo; exit; }
    done ) &
  vigia=$!
  # compilar una vez: el núcleo (6,5 MB de ensamblador; NASM tarda minutos)
  # se ensambla aquí mientras las partes arrancan; las que lo piden antes de
  # que acabe esperan a este (flock) y luego lo cogen hecho.
  # (SR-6) Y A LA VEZ, de verdad (el NASM de verdad, sin memoria), para
  # comparar: si la memoria de NASM no da lo mismo que NASM (una entrada
  # cambiada), las partes han probado otro núcleo: res/nasm.verdad lo dice, la
  # entrada se tira y la corrida sale ROJO. El veredicto espera a esto.
  local pre=
  if [ "$I" = 1 ] && [ -n "$MEMORIA_NASM" ]; then
    # (en su propia sesión, apuntada en pids/pre; como root, igual que las
    # partes: la memoria de NASM es de root)
    setsid sudo -n env R="$R" MEMORIA_NASM="$MEMORIA_NASM" NREAL="$NREAL" VER="$VER" NUCLEO="$NUCLEO" PATH="$PATH" bash -c "$APUNTA"' > "$R/pids/pre"
      cd "$R/base/castel" && mkdir -p "$R/pre" && t0=$(date +%s) &&
      python3 -I ccastel.py "$NUCLEO" -o "$R/pre/semilla.asm" > /dev/null || { echo VERDAD-SIN-ASM > "$R/res/nasm.verdad"; exit 1; }
      ( env $MEMORIA_NASM PATH="$R/bin:$PATH" nasm -f bin "$R/pre/semilla.asm" -o "$R/pre/SEMILLA.BIN" &&
        echo "  (el núcleo, compilado una vez para todas: $(( $(date +%s) - t0 )) s)" ) &
      env -u NASMENV "$NREAL" -f bin "$R/pre/semilla.asm" -o "$R/pre/VERDAD.BIN" 2> /dev/null; rv=$?
      wait
      k=$( { printf "%s\n%s\n" "$VER" bin; cat "$R/pre/semilla.asm"; } | sha256sum | cut -c1-64)
      [ $rv = 0 ] || { echo "VERDAD-FALLA $k" > "$R/res/nasm.verdad"; exit 1; }
      sv=$(sha256sum < "$R/pre/VERDAD.BIN" | cut -c1-64)
      # (con el cerrojo de esa entrada: nadie la está escribiendo ahora)
      exec 9> "$R/nasm/$k.lock"; flock 9
      if [ -f "$R/nasm/$k.bin" ] && [ ! -L "$R/nasm/$k.bin" ]; then
        sm=$(sha256sum < "$R/nasm/$k.bin" | cut -c1-64)
        if [ "$sm" = "$sv" ]; then echo "IGUAL $sv $k"
        else rm -f -- "$R/nasm/$k.bin" "$R/nasm/$k.sum" "$R/nasm/$k.err"; echo "DISTINTA $sv $sm $k"; fi
      else echo "SIN-ENTRADA $sv $k"; fi > "$R/res/nasm.verdad"
      echo "  (el núcleo, ensamblado también de verdad y comparado: $(cut -d" " -f1 "$R/res/nasm.verdad"), $(( $(date +%s) - t0 )) s)"' &
    pre=$!
  fi
  awk '{ print $0, NR }' "$R/plan.$I" | xargs -P "$N" -L 1 bash "$R/corredor.sh" parte "$R" "$I" &
  local xa=$!
  [ -f "$R/.repetir" ] && repetidor "$R" "$N" "$xa"
  wait "$xa"
  # (SR-6) el veredicto espera a la comprobación de verdad del núcleo
  if [ -n "$pre" ] && kill -0 "$pre" 2> /dev/null; then
    echo "  (las partes han acabado: espero al núcleo ensamblado de verdad, para comparar)"
    wait "$pre"
  fi
  rm -f "$R/pids/pre"
  local hs; hs=$(pgrep -P "$vigia")    # (y su «sleep», que si no tiene la conexión abierta hasta un minuto)
  kill $vigia $hs 2> /dev/null
  wait 2> /dev/null
  trap - PIPE HUP INT TERM
  rm -f "$R/pids/corre"
  echo "  (fin)"
}

# ------------------------------------------------------------ en el lanzador
lanzador() {
  local REF=HEAD N= REPETIR=1 SOLO_FALLIDAS= SIN_MEMORIA= ALFA= CONSERVA= QUITA= PARTES=()
  while [ $# -gt 0 ]; do
    case $1 in
      -j) N=$2; shift 2 ;;
      -r) REF=$2; shift 2 ;;
      --sin-repetir) REPETIR=; shift ;;
      --solo-fallidas) SOLO_FALLIDAS=1; shift ;;
      --sin-memoria) SIN_MEMORIA=1; shift ;;
      --alfabetico) ALFA=1; shift ;;
      --conserva) CONSERVA=1; shift ;;
      --sin) QUITA="$QUITA $(echo "$2" | tr ',' ' ')"; shift 2 ;;
      -h|--help) sed -n '2,/^set -u/p' "$YO" | sed '$d; s/^# \{0,1\}//'; exit 0 ;;
      -*) echo "suite_rapida.sh: no sé qué es «$1» (mire --help)"; exit 3 ;;
      *) PARTES+=("$1"); shift ;;
    esac
  done
  local RAIZ_GIT; RAIZ_GIT=$(git -C "$AQUI" rev-parse --show-toplevel) || { echo "No estoy en el repositorio"; exit 3; }
  cd "$RAIZ_GIT"
  local SHA; SHA=$(git rev-parse --short=8 "$REF^{commit}") || { echo "No conozco el commit «$REF»"; exit 3; }
  # (los tiempos guardados los cambia la propia suite: esos no cuentan)
  [ -n "$(git status --porcelain --untracked-files=no 2> /dev/null | grep -v 'castel/suite_rapida_tiempos\.txt$')" ] && [ "$REF" = HEAD ] && \
    echo "Ojo: hay cambios sin guardar en commit; se prueba $SHA tal cual (sin ellos)."
  # (CORRIDA DE PRUEBA) lo que hace de esta una corrida de prueba: el informe y la línea lo dicen
  local PRUEBA=
  [ "${SUITE_RAPIDA_PRUEBA:-}" = 1 ] && PRUEBA="SUITE_RAPIDA_PRUEBA=1"
  [ -n "${SUITE_RAPIDA_NUCLEO:-}" ] && PRUEBA="${PRUEBA:+$PRUEBA, }núcleo $SUITE_RAPIDA_NUCLEO"
  [ -n "${SUITE_RAPIDA_NASM_MINIMO:-}" ] && PRUEBA="${PRUEBA:+$PRUEBA, }NASM_MINIMO=$SUITE_RAPIDA_NASM_MINIMO"
  local RAIZ_PC=${SUITE_RAPIDA_RAIZ:-/mnt/castelpc}
  [[ $RAIZ_PC =~ ^(/[A-Za-z0-9_][A-Za-z0-9_.-]*)+$ ]] || { echo "SUITE_RAPIDA_RAIZ rara («$RAIZ_PC»): solo letras, números, «_», «.» y «-», sin «..»"; exit 3; }
  local DONDE=${DONDE:-}
  if [ -z "$DONDE" ]; then if mountpoint -q "$RAIZ_PC" 2> /dev/null; then DONDE=aqui; else DONDE=pc; fi; fi
  case $DONDE in pc|aqui) ;; *) echo "DONDE es «pc» o «aqui», no «$DONDE»"; exit 3 ;; esac
  local DEST=${DEST:-carlos@100.112.44.3}
  local SSHC=(ssh -p "${PORT:-2222}" -i "${KEY:-/root/.ssh/id_ed25519_pc_albinyana}" -o BatchMode=yes -o ConnectTimeout=15 -o ServerAliveInterval=30 -o ServerAliveCountMax=6 "$DEST")
  # (la raíz va delante de cada orden, para las funciones que se llevan con declare -f)
  # (y, si se dan, el núcleo y el tamaño mínimo de la memoria de NASM: solo para las pruebas del lanzador)
  local EXTRA=
  if [ -n "${SUITE_RAPIDA_NUCLEO:-}" ]; then
    [[ $SUITE_RAPIDA_NUCLEO =~ ^[A-Za-z0-9_][A-Za-z0-9_/-]*\.cas$ && $SUITE_RAPIDA_NUCLEO != *"/.."* ]] || { echo "SUITE_RAPIDA_NUCLEO raro"; exit 3; }
    EXTRA="$EXTRA export SUITE_RAPIDA_NUCLEO='$SUITE_RAPIDA_NUCLEO';"
  fi
  if [ -n "${SUITE_RAPIDA_NASM_MINIMO:-}" ]; then
    [[ $SUITE_RAPIDA_NASM_MINIMO =~ ^[0-9]+$ ]] || { echo "SUITE_RAPIDA_NASM_MINIMO raro"; exit 3; }
    EXTRA="$EXTRA export SUITE_RAPIDA_NASM_MINIMO='$SUITE_RAPIDA_NASM_MINIMO';"
  fi
  remoto() { if [ $DONDE = aqui ]; then bash -c "export SUITE_RAPIDA_RAIZ='$RAIZ_PC';$EXTRA $1"; else "${SSHC[@]}" "export SUITE_RAPIDA_RAIZ='$RAIZ_PC';$EXTRA $1"; fi; }
  # cada corrida, su carpeta (dos a la vez del mismo commit no se pisan)
  local SAL=$RAIZ_GIT/build/suite-rapida/$SHA-$(date +%Y%m%d-%H%M%S) ANT
  local TIEMPOS=$AQUI/suite_rapida_tiempos.txt ENTORNO=$AQUI/suite_rapida_entorno.txt
  local INFORME=$AQUI/suite_rapida_informe.py MEMORIA_LOCAL=$RAIZ_GIT/build/suite-rapida/memoria-nasm
  local PESADAS=${PESADAS:-pae memoria grandes ntfsexfat ntfsescritura}
  local PLAZO_MAX=${PLAZO_MAX:-7200} PLAZO_MIN=${PLAZO_MIN:-1200}

  # 1) las partes: de pruebas.sh de ESE commit
  local TODAS
  TODAS=$(git show "$REF:castel/pruebas.sh" | sed -n 's/^case "${SOLO:-}" in \([a-z0-9|]*\)) SOLO08=.*/\1/p' | head -1 | tr '|' ' ')
  [ -n "$TODAS" ] || { echo "No encuentro la lista de partes en castel/pruebas.sh ($SHA)"; exit 3; }
  TODAS="16 8 06 07 castel32 castel64 $TODAS"
  if [ -n "$SOLO_FALLIDAS" ]; then
    ANT=$(ls -d "$RAIZ_GIT"/build/suite-rapida/$SHA-*/fallidas.txt 2> /dev/null | sort | tail -1)
    [ -n "$ANT" ] || { echo "No hay corrida anterior de $SHA con su lista de fallidas (build/suite-rapida/$SHA-*/fallidas.txt)"; exit 3; }
    echo "Repito las fallidas de $(dirname "$ANT")"
    PARTES=($(cat "$ANT"))
    [ ${#PARTES[@]} -gt 0 ] || { echo "La última corrida de $SHA no tuvo fallidas."; exit 0; }
  fi
  [ ${#PARTES[@]} -gt 0 ] || PARTES=($TODAS)
  local p q
  if [ -n "$QUITA" ]; then
    for q in $QUITA; do case " $TODAS " in *" $q "*) ;; *) echo "«$q» (de --sin) no es una parte de pruebas.sh ($SHA)"; exit 3 ;; esac; done
    local QUEDAN=()
    for p in "${PARTES[@]}"; do case " $QUITA " in *" $p "*) ;; *) QUEDAN+=("$p") ;; esac; done
    PARTES=("${QUEDAN[@]}")
    [ ${#PARTES[@]} -gt 0 ] || { echo "Con --sin no queda ninguna parte."; exit 3; }
  fi
  for p in "${PARTES[@]}"; do
    case " $TODAS errores 32 08 " in *" $p "*) ;; *) echo "«$p» no es una parte de pruebas.sh ($SHA)"; exit 3 ;; esac
  done

  # 2) el PC: ¿llego?, ¿tmpfs?, ¿sitio?, ¿RAM?, ¿carga?
  if [ $DONDE = pc ]; then "${SSHC[@]}" true 2> /dev/null || { echo "No llego al PC de Albinyana ($DEST). ¿Está encendido, con WSL y Tailscale?"; exit 3; }; fi
  local EST
  EST=$(remoto "$(declare -f estado_pc); estado_pc '$RAIZ_PC'") || { echo "No puedo mirar el estado del PC"; exit 3; }
  local TMPFS MONTADO LIBRE_MB MEM_MB CARGA HILOS QEMUS SUDO FALTA
  eval "$(echo "$EST" | grep -E '^(TMPFS|MONTADO|LIBRE_MB|MEM_MB|CARGA|HILOS|QEMUS|SUDO)=[A-Za-z0-9._]*$')"
  FALTA=$(echo "$EST" | sed -n 's/^FALTA=//p')
  echo "PC: $RAIZ_PC ${TMPFS:-?} (${LIBRE_MB:-?} MB libres), RAM libre ${MEM_MB:-?} MB, carga ${CARGA:-?} con ${HILOS:-?} hilos, ${QEMUS:-?} QEMU en marcha (de otros)."
  if [ "${SUITE_RAPIDA_PRUEBA:-}" = 1 ]; then
    # (solo para castel/suite_rapida_pruebas.sh: una raíz de mentira en /tmp, sin QEMU)
    echo "(SUITE_RAPIDA_PRUEBA=1: sin mirar si $RAIZ_PC es un tmpfs ni si falta algo: es la prueba del lanzador)"
    FALTA=
  else
    [ "${MONTADO:-}" = si ] && [ "${TMPFS:-}" = tmpfs ] || { echo "PARO: $RAIZ_PC no es un tmpfs montado en el PC (no lo monto yo: no se toca la configuración del PC)."; exit 3; }
  fi
  [ "${SUDO:-}" = si ] || { echo "PARO: en el PC, sudo pide contraseña (las partes montan imágenes con losetup)."; exit 3; }
  [ -z "$FALTA" ] || { echo "PARO: en el PC faltan: $FALTA (no se instala nada desde aquí)."; exit 3; }
  local NPED=${N:-12} NMAX
  # cada carril, un QEMU (-smp hasta 4, casi siempre esperando) y sus
  # compilaciones: unos 2 hilos libres y 1 GB de RAM por carril
  NMAX=$(awk -v h="$HILOS" -v c="$CARGA" -v m="$MEM_MB" 'BEGIN { a = int((h - c) / 2); b = int((m - 4096) / 1024); n = (a < b) ? a : b; if (n < 1) n = 1; print n }')
  N=$NPED
  if [ "$N" -gt "$NMAX" ]; then
    echo "El PC ya está cargado (carga $CARGA, $MEM_MB MB libres): $NMAX carriles en vez de $NPED."
    N=$NMAX
  fi
  [ ${#PARTES[@]} -lt "$N" ] && N=${#PARTES[@]}
  # (unos 300 MB por carril: la copia del árbol, 113 MB, y lo que hace cada parte;
  # y 3 GB para la pesada del momento: sus discos grandes son dispersos)
  local NECESITA=$(( 1500 + 300 * N ))
  for p in "${PARTES[@]}"; do case " $PESADAS " in *" $p "*) NECESITA=$(( NECESITA + 3000 )); break ;; esac; done
  [ "${LIBRE_MB:-0}" -ge "$NECESITA" ] || { echo "PARO: en $RAIZ_PC hay ${LIBRE_MB:-0} MB libres y hacen falta unos $NECESITA ($N carriles$(case " ${PARTES[*]} " in *" pae "*|*" grandes "*|*" ntfsexfat "*) echo ", con las pesadas";; esac)). Pruebe con menos carriles (-j) o espere a que acaben los demás."; exit 3; }
  [ "${MEM_MB:-0}" -ge 3072 ] || { echo "PARO: el PC tiene solo ${MEM_MB:-0} MB de RAM libres."; exit 3; }

  # 3) el plan: las largas primero (según lo que tardaron la otra vez), cada una con su plazo
  mkdir -p "$SAL"
  local PLAN; PLAN=$(python3 -I "$INFORME" plan --tiempos "$TIEMPOS" --pesadas "$PESADAS" --plazo-max $PLAZO_MAX --plazo-min $PLAZO_MIN ${ALFA:+--alfabetico} "${PARTES[@]}") || exit 3
  echo "$PLAN" > "$SAL/plan.1"

  # 4) la carpeta propia en el PC, con el árbol EXACTO del commit
  # (corta a propósito: mire «parte»; el commit va dentro, en .suite-rapida)
  local R=$RAIZ_PC/suite-rapida-$(date +%H%M%S)
  local INICIO; INICIO=$(date +%s)
  limpia() {
    if [ -n "$CONSERVA" ]; then echo "(--conserva: la carpeta del PC se queda: $R; bórrela a mano)"; return; fi
    remoto "$(declare -f carpeta_buena borra mata); mata '$R'; borra '$R'" > /dev/null 2>&1
  }
  # las tandas largas van en segundo plano con «wait», para que un kill (TERM)
  # o Ctrl+C se atiendan en el momento y no al acabar la tanda
  local HIJO=
  tanda() {
    local r
    remoto "bash '$R/corredor.sh' corre '$R' '$1' '$2'" < /dev/null & HIJO=$!
    wait $HIJO; r=$?; HIJO=
    [ $r = 0 ] || echo "OJO: la tanda $2 ha acabado con el código $r (255: se ha cortado la conexión con el PC; 4: la han parado allí). Lo que no haya acabado sale como «sin correr»."
  }
  trap 'echo; echo "Parado: limpio la carpeta del PC..."; trap - INT TERM HUP; [ -n "$HIJO" ] && kill $HIJO 2> /dev/null; limpia; exit 4' INT TERM HUP
  carpeta_buena "$R" || { echo "PARO: la carpeta «$R» no es buena"; exit 3; }
  remoto "$(declare -f carpeta_buena borra viejas); viejas"
  remoto "cd '${R%/*}' && mkdir '$R' && cd '$R' && mkdir -p base bin res pids && sudo -n install -d -m 0755 nasm && chmod 1777 res && touch res/nasm.traza && chmod 666 res/nasm.traza && echo '$SHA' > .suite-rapida && touch ${CONSERVA:+.conserva} .suite-rapida" || { echo "PARO: no puedo crear $R en el PC"; exit 3; }
  echo "Llevo el árbol de $SHA al PC ($R)..."
  if [ $DONDE = aqui ]; then git archive "$SHA" | tar -xf - -C "$R/base"; else git archive "$SHA" | "${SSHC[@]}" "tar -xf - -C '$R/base'"; fi || { echo "PARO: no se ha podido llevar el árbol"; limpia; exit 3; }
  # el corredor y la memoria de NASM son los de este lanzador (no los del commit probado)
  local SUBE="cat > '$R/corredor.sh' && chmod +x '$R/corredor.sh'"
  if [ $DONDE = aqui ]; then bash -c "$SUBE" < "$YO"; else "${SSHC[@]}" "$SUBE" < "$YO"; fi
  if [ -z "$SIN_MEMORIA" ]; then
    SUBE="cat > '$R/bin/nasm' && chmod +x '$R/bin/nasm'"
    if [ $DONDE = aqui ]; then bash -c "$SUBE" < "$AQUI/suite_rapida_nasm.sh"; else "${SSHC[@]}" "$SUBE" < "$AQUI/suite_rapida_nasm.sh"; fi
    # (SR-7) lo que se guarda AQUÍ, en el lanzador, entre corridas (y se lleva
    # al PC) es SOLO el núcleo (el que la comprobación de verdad dio por bueno,
    # «clave-nucleo»): si no ha cambiado, nadie espera los 7-8 minutos de NASM
    # del principio. Lo demás (unas 50 entradas pequeñas) nace cada corrida en
    # una memoria vacía y de root, que vale solo lo que dura la corrida.
    local kn=; kn=$(head -c 64 "$MEMORIA_LOCAL/clave-nucleo" 2> /dev/null)
    if [ -d "$MEMORIA_LOCAL" ]; then
      find "$MEMORIA_LOCAL" -mindepth 1 -maxdepth 1 ! \( -type f \( -name "$kn.bin" -o -name "$kn.sum" -o -name "$kn.err" -o -name clave-nucleo \) \) -exec rm -rf --one-file-system -- {} + 2> /dev/null
      [[ $kn =~ ^[0-9a-f]{64}$ ]] || rm -f "$MEMORIA_LOCAL"/*
    fi
    if [[ $kn =~ ^[0-9a-f]{64}$ ]] && [ -f "$MEMORIA_LOCAL/$kn.bin" ]; then
      # (como root, de root, y fuera lo que no sea un archivo de verdad: enlaces, carpetas)
      SUBE="sudo -n tar -xf - -C '$R/nasm' --no-same-owner --no-same-permissions && sudo -n find '$R/nasm' -mindepth 1 ! -type f -delete"
      if [ $DONDE = aqui ]; then tar -C "$MEMORIA_LOCAL" -cf - "$kn.bin" "$kn.sum" "$kn.err" | bash -c "$SUBE"; else tar -C "$MEMORIA_LOCAL" -cf - "$kn.bin" "$kn.sum" "$kn.err" | "${SSHC[@]}" "$SUBE"; fi
    fi
  fi
  local f sube
  for f in "$SAL/plan.1:plan.1" "$INFORME:informe.py" "$ENTORNO:entorno.txt"; do
    sube="cat > '$R/${f##*:}'"
    if [ $DONDE = aqui ]; then bash -c "$sube" < "${f%:*}"; else "${SSHC[@]}" "$sube" < "${f%:*}"; fi
  done
  [ -n "$REPETIR" ] && remoto "touch '$R/.repetir'"
  echo "${#PARTES[@]} partes en $N carriles$( [ -n "$SIN_MEMORIA" ] && echo ', sin la memoria de NASM')$( [ -n "$ALFA" ] && echo ', en orden alfabético'); las largas primero: $(head -5 "$SAL/plan.1" | cut -d' ' -f1 | tr '\n' ' ')..."

  # 5) todas, de N en N (y las que fallan, otra vez en cuanto hay sitio)
  tanda $N 1
  traer() {
    rm -rf "$SAL/res"; mkdir -p "$SAL/res"
    if [ $DONDE = aqui ]; then tar -C "$R" -cf - res; else "${SSHC[@]}" "tar -C '$R' -cf - res"; fi | tar -xmf - -C "$SAL"
  }
  traer
  trap - INT TERM HUP
  # la memoria de NASM, de vuelta al lanzador: (SR-7) SOLO el núcleo, y solo si
  # la comprobación de verdad lo dio por bueno (SR-6: si no coincidía, fuera)
  if [ -z "$SIN_MEMORIA" ]; then
    mkdir -p "$MEMORIA_LOCAL"
    local vv; vv=$(cat "$SAL/res/nasm.verdad" 2> /dev/null)
    set -- $vv
    case ${1:-} in
      IGUAL)
        if [[ ${3:-} =~ ^[0-9a-f]{64}$ ]]; then
          local tmpm; tmpm=$(mktemp -d "$MEMORIA_LOCAL.XXXXXX")
          if [ $DONDE = aqui ]; then tar -C "$R/nasm" -cf - "$3.bin" "$3.sum" "$3.err"; else "${SSHC[@]}" "tar -C '$R/nasm' -cf - '$3.bin' '$3.sum' '$3.err'"; fi 2> /dev/null | tar --warning=no-timestamp -xf - -C "$tmpm" 2> /dev/null
          if [ -f "$tmpm/$3.bin" ] && [ -f "$tmpm/$3.sum" ] && [ "$(sha256sum < "$tmpm/$3.bin" | cut -c1-64)" = "$2" ]; then
            find "$MEMORIA_LOCAL" -mindepth 1 -maxdepth 1 -exec rm -rf --one-file-system -- {} +
            mv "$tmpm/$3".* "$MEMORIA_LOCAL"/ && echo "$3" > "$MEMORIA_LOCAL/clave-nucleo"
          fi
          rm -rf --one-file-system -- "$tmpm"
        fi ;;
      DISTINTA) [[ ${4:-} =~ ^[0-9a-f]{64}$ ]] && rm -f -- "$MEMORIA_LOCAL/$4".* ;;
    esac
  fi
  limpia

  # 7) el informe y la línea
  local MIN=$(( ($(date +%s) - INICIO + 59) / 60 ))
  python3 -I "$INFORME" informe --res "$SAL/res" --entorno "$ENTORNO" --plan "$SAL/plan.1" --tiempos "$TIEMPOS" \
    --commit "$SHA" --carriles "$N" --minutos "$MIN" --salida "$SAL/informe.txt" --fallidas "$SAL/fallidas.txt" \
    $( [ -n "$SIN_MEMORIA$ALFA" ] && echo --sin-guardar-tiempos ) $( [ -z "$SIN_MEMORIA" ] && echo --memoria ) ${PRUEBA:+--prueba "$PRUEBA"} ${CONSERVA:+--carpeta-pc $R} ${QUITA:+--quitadas "$(echo $QUITA)"}
}

case "${1:-}" in
  parte) shift; parte "$@" ;;
  corre) shift; corre "$@" ;;
  mata) shift; mata "$@" ;;     # (a mano: «corredor.sh mata <carpeta>», lo de esa carpeta, fuera)
  *) lanzador "$@" ;;
esac
