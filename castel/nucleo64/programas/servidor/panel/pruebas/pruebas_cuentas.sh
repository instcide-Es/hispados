# Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
# nucleo64/programas/servidor/panel/pruebas/pruebas_cuentas.sh - las cuentas y
# lo que el Panel guarda por su NOMBRE (E0, 29/12/2026; docs/64/PANEL.md §4),
# en el anfitrión. NO se corre sola: la lee pruebas_panel.sh («.»), con su
# casa, su ayudante en marcha y sus ok/ko; USUARIOS, el de la prueba
# (-DCU_PRUEBA, con la misma base).
#   - (E0-c) al dejar de ser de administrador, o al borrarse, el ayudante quita
#     el 2FA, los códigos de alta y las IP de siempre de la cuenta: visto dos
#     repasos y con la base entera (quitar y devolver ADMIN en 4 s, o una línea
#     rara en la base, no quitan nada); y al CREAR una cuenta con el nombre de
#     una de antes se quita en el momento (no hereda el secreto TOTP);
#   - (E0-d) «PANEL 2fa-quita» vale para un nombre que ya no es de
#     administrador o que ya no existe;
#   - una cuenta que se llame «alta» puede tener 2FA (su línea no se confunde
#     con un código de alta), y quitársela no toca los códigos de alta de otras.
echo "== las cuentas y el panel (E0) =="
UB=$C/.hispa/usuarios; F2=$C/.hispa/panel/2fa.txt; CO=$C/.hispa/panel/conocidas.txt
US() { "$A/bin/USUARIOS" "$@" 2>&1; }
pn() { "$A/bin/PANEL" "$@" 2>&1; }
sec2() { sed -n "s/^$1:\([A-Z2-7]*\):.*/\1/p" "$F2"; }
hasta_sin() {   # CUENTA SEGUNDOS: espera a que no quede nada suyo en 2fa.txt ni en conocidas.txt; 0 si ya no queda
  local k; for k in $(seq 1 $(($2 * 2))); do grep -q "^$1:\|^alta:$1:" "$F2" 2> /dev/null || grep -q "^$1 " "$CO" 2> /dev/null || return 0; sleep 0.5; done; return 1; }
cp "$UB" "$A/e0-usuarios.antes"; cp "$F2" "$A/e0-2fa.antes"; [ -f "$CO" ] && cp "$CO" "$A/e0-conocidas.antes"
ana0=$(grep -c "^anamaria" "$F2" "$CO" 2> /dev/null | paste -sd ' ')
# dos administradoras más, con su 2FA, un código de alta y sus IP de siempre
o1=$(printf 'Luisa-clave-1\nLuisa-clave-1\n' | US crea luisa --admin); o2=$(printf 'Marcos-clave-1\nMarcos-clave-1\n' | US crea marcos --admin)
pn 2fa luisa > "$A/e0-2fa-luisa.txt"; pn alta marcos > "$A/e0-alta-marcos.txt"
printf 'luisa 203.0.113.9\nmarcos 203.0.113.10\nluisa 203.0.113.11\n' >> "$CO"
s1=$(sec2 luisa)
# a) quitar y devolver ADMIN en 4 s: nada
US admin luisa no > /dev/null; sleep 4; US admin luisa si > /dev/null; sleep 25; sa=$(sec2 luisa); ca=$(grep -c "^luisa " "$CO")
# b) sin ADMIN, pero la base con una línea que no se entiende: nada
US admin luisa no > /dev/null; cp "$UB" "$A/e0-usuarios.sin"; echo "Esto:no:es:una:cuenta" >> "$UB"; sleep 25; sb=$(sec2 luisa); cb=$(grep -c "^luisa " "$CO")
# c) sin ADMIN y la base bien: fuera su 2FA y sus IP; lo de las demás, no
cp "$A/e0-usuarios.sin" "$UB"; hasta_sin luisa 40; xc=$?; sc=$(sec2 luisa); cc=$(grep -c "^luisa " "$CO")
mc=$(grep -c "^alta:marcos:" "$F2"); mcc=$(grep -c "^marcos " "$CO"); ana1=$(grep -c "^anamaria" "$F2" "$CO" 2> /dev/null | paste -sd ' ')
# d) una cuenta que ya no está en la base sin haber pasado por «USUARIOS borra» (que lo quita
# él en el momento: pruebas_usuarios.sh), p. ej. una base restaurada de una copia: lo quita el
# repaso del ayudante. Luego, «USUARIOS borra» de otra, con el ayudante en marcha: en el momento
grep -v '^marcos:' "$UB" > "$UB.sin" && cat "$UB.sin" > "$UB" && unlink "$UB.sin"; hasta_sin marcos 40; xd=$?
o3=$(printf 'Marta-clave-1\nMarta-clave-1\n' | US crea marta --admin; pn alta marta > /dev/null; echo "marta 203.0.113.12" >> "$CO"; grep -c "^alta:marta:" "$F2"; US borra marta)
xe=1; grep -q "^1$" <<< "$o3" && ! grep -q "^alta:marta:\|^marta:" "$F2" && ! grep -q "^marta " "$CO" && xe=0
if grep -q "cuenta «luisa» creada" <<< "$o1" && [ ${#s1} = 32 ] && [ "$sa" = "$s1" ] && [ "$ca" = 2 ] && [ "$sb" = "$s1" ] && [ "$cb" = 2 ] && [ $xc = 0 ] && [ -z "$sc" ] && [ "$cc" = 0 ] \
   && [ "$mc" = 1 ] && [ "$mcc" = 1 ] && [ "$ana0" = "$ana1" ] && grep -q "cuenta «marta» borrada" <<< "$o3" && [ $xd = 0 ] && [ $xe = 0 ] \
   && grep -q "«luisa» ya no es de administrador: lo que quedaba a su nombre en el panel (el 2FA, sus códigos y sus IP de siempre: 3 líneas), quitado" "$A/ayudante.txt" \
   && grep -q "«marcos» ya no existe: lo que quedaba a su nombre en el panel (el 2FA, sus códigos y sus IP de siempre: 2 líneas), quitado" "$A/ayudante.txt" && ! grep -qF "$s1" "$A/ayudante.txt"; then
  ok "[E0-c] una cuenta que deja de ser de administrador (o se borra): quitar y devolver ADMIN en 4 s no quita nada; con una línea rara en la base, tampoco; con la base bien, el ayudante quita su 2FA (el secreto TOTP y los códigos), su código de alta y sus IP de siempre, visto dos repasos (también los de una cuenta que desaparece de la base sin «USUARIOS borra»); «USUARIOS borra» los quita en el momento; lo de las demás cuentas, no"
else ko "[E0-c] el 2FA y las IP de siempre de una cuenta que ya no es de administrador (o no existe) se quedan: crea «$(tail -1 <<< "$o1" | cut -c1-80)»; secreto ${#s1}; ida y vuelta: sigue $([ "$sa" = "$s1" ] && echo sí || echo NO), IP $ca; línea rara: sigue $([ "$sb" = "$s1" ] && echo sí || echo NO), IP $cb; base bien: $([ -z "$sc" ] && echo quitado || echo "SIGUE el secreto"), IP $cc (0), marcos alta $mc IP $mcc; anamaria «$ana0»→«$ana1»; borrada marcos: $([ $xd = 0 ] && echo quitado || echo SIGUE) | $(grep -a 'lo que quedaba' "$A/ayudante.txt" | tail -2 | paste -sd ' ' | cut -c1-300)"; fi
# (E0-c) al crear: luisa otra vez administradora con su 2FA; se borra y se crea otra «luisa»
# en el momento (sin dar tiempo a ningún repaso): la nueva no hereda nada
US admin luisa si > /dev/null; pn 2fa luisa > "$A/e0-2fa-luisa2.txt"; printf 'luisa 203.0.113.12\n' >> "$CO"; pn alta luisa > /dev/null
s2=$(sec2 luisa); n2=$(grep -c "^luisa:\|^alta:luisa:" "$F2")
o4=$(US borra luisa); o5=$(printf 'Otra-luisa-2\nOtra-luisa-2\n' | US crea luisa --admin)
s3=$(sec2 luisa); n3=$(grep -c "^luisa:\|^alta:luisa:" "$F2"); c3=$(grep -c "^luisa " "$CO"); ana2=$(grep -c "^anamaria" "$F2" "$CO" 2> /dev/null | paste -sd ' ')
o6=$(pn 2fa-quita luisa)
if [ ${#s2} = 32 ] && [ "$s2" != "$s1" ] && [ "$n2" = 2 ] && grep -q "cuenta «luisa» borrada" <<< "$o4" && grep -q "cuenta «luisa» creada" <<< "$o5" && [ -z "$s3" ] && [ "$n3" = 0 ] && [ "$c3" = 0 ] \
   && [ "$ana0" = "$ana2" ] && grep -q "«luisa» no tiene 2FA" <<< "$o6"; then
  ok "[E0-c] «USUARIOS borra luisa» y, en el momento, «USUARIOS crea luisa --admin» (otra persona): la cuenta nueva no hereda el secreto TOTP, ni el código de alta, ni las IP de siempre de la de antes (se quitan al crearla, sin esperar a ningún repaso); lo de anamaria, intacto"
else ko "[E0-c] una cuenta nueva con el nombre de una de antes HEREDA su 2FA: el secreto de la de antes $([ -n "$s3" ] && [ "$s3" = "$s2" ] && echo "SIGUE (el mismo)" || echo "«${#s3} letras»"), líneas suyas en 2fa.txt $n2→$n3, IP de siempre $c3; anamaria «$ana0»→«$ana2»; 2fa-quita: $(cut -c1-80 <<< "$o6") | $(tail -1 <<< "$o5" | cut -c1-100)"; fi
# (E0-d) 2fa-quita con un nombre que ya no existe, con uno que no es de administrador, y con
# uno que no es un nombre (en el momento: antes de que ningún repaso los quite)
printf 'fantasma:ABCDEFGHIJKLMNOPQRSTUVWXYZ234567:0:\nalta:fantasma:99999999999:x$y\npepe:ABCDEFGHIJKLMNOPQRSTUVWXYZ234567:0:\n' >> "$F2"; printf 'fantasma 203.0.113.20\n' >> "$CO"
d1=$(pn 2fa-quita fantasma); d1x=$?; f1=$(grep -c "^fantasma:\|^alta:fantasma:" "$F2"); f1c=$(grep -c "^fantasma " "$CO")
d2=$(pn 2fa-quita pepe); p1=$(grep -c "^pepe:" "$F2"); d3=$(pn 2fa-quita "Mal:Nombre"); d4=$(pn 2fa-quita fantasma); ana3=$(grep -c "^anamaria" "$F2" "$CO" 2> /dev/null | paste -sd ' ')
if [ $d1x = 0 ] && [ "$f1" = 0 ] && [ "$f1c" = 0 ] && grep -q "«fantasma» ya no existe: lo que quedaba a su nombre (el 2FA del panel, sus códigos y sus IP de siempre: 3 líneas), quitado" <<< "$d1" \
   && [ "$p1" = 0 ] && grep -q "«pepe» no es de administrador: lo que quedaba a su nombre .*1 línea), quitado" <<< "$d2" && grep -q "no es un nombre de cuenta" <<< "$d3" \
   && grep -q "no queda nada a nombre de «fantasma»" <<< "$d4" && [ "$ana0" = "$ana3" ]; then
  ok "[E0-d] «PANEL 2fa-quita» con un nombre que ya no existe (fantasma) o que no es de administrador (pepe): quita su 2FA, sus códigos de alta y sus IP de siempre y lo dice; otra vez, «no queda nada»; algo que no es un nombre, no; lo de anamaria, intacto"
else ko "[E0-d] «PANEL 2fa-quita» con un nombre que ya no es de administrador o no existe: «$(cut -c1-110 <<< "$d1")» (código $d1x; quedan $f1 líneas en 2fa.txt y $f1c IP); pepe: «$(cut -c1-90 <<< "$d2")» (quedan $p1); mal nombre: «$(cut -c1-60 <<< "$d3")»; otra vez: «$(cut -c1-60 <<< "$d4")»; anamaria «$ana0»→«$ana3»"; fi
# una cuenta que se llama «alta»: su 2FA se lee (no es un código de alta); quitarlo no toca los
# códigos de alta de las demás
# («alta» ya no se da a una cuenta nueva, E0-1: aquí, una de antes, puesta en la base como estaba)
echo "alta:1077:1:Alta:$("$A/haz_phc" "$CL")" >> "$UB"; mkdir -p "$C/alta"; pn alta luisa > /dev/null
e1=$(pn 2fa alta); sa1=$(sec2 alta); e2=$(pn 2fa-quita alta); sa2=$(sec2 alta); al=$(grep -c "^alta:luisa:" "$F2")
if grep -q "^El 2FA de «alta»" <<< "$e1" && [ ${#sa1} = 32 ] && grep -q "el 2FA de «alta», quitado" <<< "$e2" && [ -z "$sa2" ] && [ "$al" = 1 ]; then
  ok "[E0] una cuenta de antes que se llama «alta» (a una nueva ya no se le da ese nombre): su 2FA se da de alta, se lee y se quita (antes su línea se tomaba por un código de alta mal escrito y «no tenía 2FA»); el código de alta de luisa, intacto"
else ko "[E0] la cuenta «alta»: 2fa «$(head -1 <<< "$e1" | cut -c1-60)» (secreto ${#sa1}); 2fa-quita «$(cut -c1-80 <<< "$e2")»; ¿sigue su línea? «${#sa2}»; el código de alta de luisa: $al"; fi
# [E0-2] si 2fa.txt no se puede leer (mayor de lo que se lee, o sin permiso), NO se escribe: antes
# «no se ha podido leer» era «no hay 2FA de nadie», y al guardar el de uno se escribía el archivo
# con solo esa entrada: se perdía el 2FA de todos los demás administradores
cp "$A/e0-usuarios.antes" "$UB"; cp "$A/e0-2fa.antes" "$F2"; sA=$(sec2 anamaria)
echo "luisa:1002:1:Luisa:$("$A/haz_phc" "$CL")" >> "$UB"
{ cat "$A/e0-2fa.antes"; head -c 1200000 /dev/zero | tr '\0' 'x' | fold -w 100 | sed 's/^/# /'; } > "$F2"
g1=$(pn alta luisa); sB=$(sec2 anamaria); t1=$(wc -c < "$F2")
cp "$A/e0-2fa.antes" "$F2"; chmod 000 "$F2"; g2=$(pn alta luisa); g3=$(pn 2fa-quita luisa); chmod 600 "$F2"; sC=$(sec2 anamaria)
cp "$A/e0-2fa.antes" "$F2"; g4=$(pn alta luisa); sD=$(sec2 anamaria); al4=$(grep -c "^alta:luisa:" "$F2")
if [ ${#sA} = 32 ] && [ "$sB" = "$sA" ] && [ "$t1" -gt 1200000 ] && [ "$sC" = "$sA" ] && grep -q "no se puede guardar" <<< "$g1" && grep -q "no se puede guardar" <<< "$g2" \
   && ! grep -q "Código de alta" <<< "$g1$g2" && grep -q "Código de alta del 2FA para «luisa»" <<< "$g4" && [ "$sD" = "$sA" ] && [ "$al4" = 1 ]; then
  ok "[E0-2] con 2fa.txt que no se puede leer (más de 1 MiB, o sin permiso), «PANEL alta luisa» no escribe y lo dice («$(grep -a 'PANEL: ' <<< "$g1" | head -1 | cut -c1-110)»): el 2FA de anamaria sigue (antes se escribía el archivo con solo la entrada de luisa y se perdía el de los demás); leyéndose bien, sí"
else ko "[E0-2] 2fa.txt ilegible y se escribe con solo una entrada: el secreto de anamaria (${#sA}) ¿sigue con el archivo grande? $([ "$sB" = "$sA" ] && echo sí || echo NO) (ahora $t1 octetos); ¿sin permiso? $([ "$sC" = "$sA" ] && echo sí || echo NO); «$(head -1 <<< "$g1" | cut -c1-100)» «$(head -1 <<< "$g2" | cut -c1-100)» «$(head -1 <<< "$g3" | cut -c1-80)»; leyéndose bien: «$(head -1 <<< "$g4" | cut -c1-60)» ($al4)"; fi
# como estaba (las pruebas que siguen: la base y el 2FA de antes)
cp "$A/e0-usuarios.antes" "$UB"; cp "$A/e0-2fa.antes" "$F2"; if [ -f "$A/e0-conocidas.antes" ]; then cp "$A/e0-conocidas.antes" "$CO"; else rm -f "$CO"; fi
