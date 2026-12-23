/* vectores.c - SMB.BIN en el anfitrión: la criptografía, NTLMv2 y la firma de
 * SMB 3.1.1 con los vectores oficiales:
 *   MD4: RFC 1320 A.5; MD5: RFC 1321 A.5; HMAC-MD5: RFC 2104 (y RFC 2202);
 *   AES-CMAC: RFC 4493 4; AES-CCM: RFC 3610 8 (paquete 1); AES-GCM: los
 *   casos 1 a 4 de «The Galois/Counter Mode of Operation» (McGrew y Viega);
 *   NTLMv2: [MS-NLMP] 4.2.4 (y 4.2.1, los valores comunes); y el sitio
 *   de los AV_PAIR del reto (retos de 1.200 a 2.000 octetos de AV: caben
 *   o se rechazan, nunca se escribe fuera);
 *   SMB 3.1.1: los vectores de «SMB 3.1.1 Pre-authentication integrity in
 *   Windows 10» (Microsoft Open Specifications, apéndices A.2 y B): la
 *   cadena SHA-512, la clave de firma y la firma AES-CMAC de la última
 *   respuesta de SESSION_SETUP.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "comun.h"
#include "../cripto.h"
#include "../ntlm.h"
#include "../nombres.h"
#include "../registro.h"

static void pruebas_cripto(void)
{
	unsigned char r[64], b[256], k[32], n[16], t[16];
	int m;

	printf("== cripto ==\n");
	md4("", 0, r);
	compara("MD4(\"\") (RFC 1320)", r, "31d6cfe0d16ae931b73c59d7e0c089c0");
	md4("abc", 3, r);
	compara("MD4(\"abc\")", r, "a448017aaf21d8525fc10ae87aa6729d");
	md4("12345678901234567890123456789012345678901234567890123456789012345678901234567890", 80, r);
	compara("MD4(80 cifras)", r, "e33b4ddc9c38f2199c3e7b164fcc0536");
	md5("", 0, r);
	compara("MD5(\"\") (RFC 1321)", r, "d41d8cd98f00b204e9800998ecf8427e");
	md5("message digest", 14, r);
	compara("MD5(\"message digest\")", r, "f96b697d7cb7938d525a2f31aaf161d0");
	md5("12345678901234567890123456789012345678901234567890123456789012345678901234567890", 80, r);
	compara("MD5(80 cifras)", r, "57edf4a22be3c955ac49da2e2107b67a");
	memset(k, 0x0b, 16);
	hmac_md5(k, 16, "Hi There", 8, 0, 0, 0, 0, r);
	compara("HMAC-MD5 (RFC 2104, caso 1)", r, "9294727a3638bb1c13f48ef8158bfc9d");
	hmac_md5((const unsigned char *)"Jefe", 4, "what do ya want ", 16, "for nothing?", 12, 0, 0, r);
	compara("HMAC-MD5 (RFC 2104, caso 2, en dos trozos)", r, "750c783e6ab0b503eaa86e310a5db738");
	hmac_sha256((const unsigned char *)"Jefe", 4, "what do ya want for nothing?", 28, 0, 0, r);
	compara("HMAC-SHA256 (RFC 4231, caso 2)", r, "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
	/* RFC 4493 */
	hex_a("2b7e151628aed2a6abf7158809cf4f3c", k, 16);
	aes_cmac(k, "", 0, r);
	compara("AES-CMAC, mensaje vacío (RFC 4493)", r, "bb1d6929e95937287fa37d129b756746");
	hex_a("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e5130c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710", b, 64);
	aes_cmac(k, b, 16, r);
	compara("AES-CMAC, 16 octetos", r, "070a16b46b4d4144f79bdd9dd04a287c");
	aes_cmac(k, b, 40, r);
	compara("AES-CMAC, 40 octetos", r, "dfa66747de9ae63030ca32611497c827");
	aes_cmac(k, b, 64, r);
	compara("AES-CMAC, 64 octetos", r, "51f0bebf7e3b9d92fc49741779363cfe");
	/* RFC 3610, paquete 1 */
	hex_a("c0c1c2c3c4c5c6c7c8c9cacbcccdcecf", k, 16);
	hex_a("00000003020100a0a1a2a3a4a5", n, 13);
	hex_a("08090a0b0c0d0e0f101112131415161718191a1b1c1d1e", b, 23);
	ccm_cifra(k, n, 13, "\x00\x01\x02\x03\x04\x05\x06\x07", 8, b, 23, t, 8);
	compara("AES-CCM, RFC 3610 paquete 1: lo cifrado", b, "588c979a61c663d2f066d0c2c0f989806d5f6b61dac384");
	compara("AES-CCM, RFC 3610 paquete 1: la marca", t, "17e8d12cfdf926e0");
	m = ccm_abre(k, n, 13, "\x00\x01\x02\x03\x04\x05\x06\x07", 8, b, 23, t, 8);
	cierto("AES-CCM: se abre y vuelve lo de antes", m == 0 && b[0] == 0x08 && b[22] == 0x1e);
	t[3] ^= 1;
	ccm_cifra(k, n, 13, "\x00\x01\x02\x03\x04\x05\x06\x07", 8, b, 23, r, 8);
	cierto("AES-CCM: con la marca cambiada, no se abre", ccm_abre(k, n, 13, "\x00\x01\x02\x03\x04\x05\x06\x07", 8, b, 23, t, 8) != 0);
	/* GCM: casos 1 a 4 de McGrew y Viega */
	memset(k, 0, 16);
	memset(n, 0, 12);
	gcm_cifra(k, n, 0, 0, b, 0, t);
	compara("AES-GCM, caso 1 (vacío)", t, "58e2fccefa7e3061367f1d57a4e7455a");
	memset(b, 0, 16);
	gcm_cifra(k, n, 0, 0, b, 16, t);
	compara("AES-GCM, caso 2: lo cifrado", b, "0388dace60b6a392f328c2b971b2fe78");
	compara("AES-GCM, caso 2: la marca", t, "ab6e47d42cec13bdf53a67b21257bddf");
	hex_a("feffe9928665731c6d6a8f9467308308", k, 16);
	hex_a("cafebabefacedbaddecaf888", n, 12);
	hex_a("d9313225f88406e5a55909c5aff5269a86a7a9531534f7da2e4c303d8a318a721c3c0c95956809532fcf0e2449a6b525b16aedf5aa0de657ba637b39", b, 60);
	gcm_cifra(k, n, "\xfe\xed\xfa\xce\xde\xad\xbe\xef\xfe\xed\xfa\xce\xde\xad\xbe\xef\xab\xad\xda\xd2", 20, b, 60, t);
	compara("AES-GCM, caso 4: lo cifrado", b, "42831ec2217774244b7221b784d0d49ce3aa212f2c02a4e035c17e2329aca12e21d514b25466931c7d8f6a5aac84aa051ba30b396a0aac973d58e091");
	compara("AES-GCM, caso 4: la marca", t, "5bc94fbc3221a5db94fae95ae7121a47");
	cierto("AES-GCM: se abre", gcm_abre(k, n, "\xfe\xed\xfa\xce\xde\xad\xbe\xef\xfe\xed\xfa\xce\xde\xad\xbe\xef\xab\xad\xda\xd2", 20, b, 60, t) == 0 && b[0] == 0xd9);
	b[5] ^= 0x40;
	cierto("AES-GCM: con un octeto cambiado, no se abre", gcm_abre(k, n, "\xfe\xed\xfa\xce\xde\xad\xbe\xef\xfe\xed\xfa\xce\xde\xad\xbe\xef\xab\xad\xda\xd2", 20, b, 60, t) != 0);
}

/* [MS-NLMP] 4.2.4: NTLMv2 con los valores comunes de 4.2.1 */
static void pruebas_ntlm(void)
{
	unsigned char ntowf[16], prueba[16], base[16], lm[24], kex[16], cifrada[16];
	static const unsigned char sc[8] = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef };
	static const unsigned char cc[8] = { 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa, 0xaa };
	unsigned char temp[200], hash[16];
	int nt;
	rc4_ctx r;

	printf("== NTLMv2 ([MS-NLMP] 4.2.4) ==\n");
	ntlm_hash_nt("Password", 8, hash);
	compara("NTOWFv1 de «Password» (MD4 de la contraseña en UTF-16)", hash, "a4f49c406510bdcab6824ee7c30fd852");
	ntlm_ntowfv2(hash, "User", "Domain", ntowf);
	compara("NTOWFv2 / ResponseKeyNT", ntowf, "0c868a403bfd7a93a3001ef22ef02e3f");
	/* temp: 01 01, 6 ceros, la hora (0), el reto del cliente, 4 ceros, los AV_PAIR del servidor, 4 ceros */
	nt = hex_a("0101000000000000" "0000000000000000" "aaaaaaaaaaaaaaaa" "00000000"
		   "02000c0044006f006d00610069006e00" "01000c005300650072007600650072000000" "0000" "00000000", temp, sizeof temp);
	ntlm_respuesta_v2(ntowf, sc, temp, nt, prueba, base);
	compara("NTProofStr", prueba, "68cd0ab851e51c96aabc927bebef6a1c");
	compara("SessionBaseKey (= KeyExchangeKey en NTLMv2)", base, "8de40ccadbc14a82f15cb0ad0de95ca3");
	ntlm_lmv2(ntowf, sc, cc, lm);
	compara("LMv2Response", lm, "86c35097ac9cec102554764a57cccc19aaaaaaaaaaaaaaaa");
	memcpy(kex, base, 16);
	memset(cifrada, 0x55, 16);
	rc4_inicia(&r, kex, 16);
	rc4(&r, cifrada, 16);
	compara("EncryptedRandomSessionKey (RC4 de 55...55 con la KeyExchangeKey)", cifrada, "c5dad2544fc9799094ce1ce90bc9d03e");
}

/* ---- SM-6: el sitio de los AV_PAIR ([MS-NLMP] 2.2.1.2 y 2.2.2.1) ---- */
static void azar_fijo(u8 *d, u32 n) { while (n--) *d++ = 0xAA; }

/* (SM-9) los nombres que da el servidor: cuáles se dan a los programas */
static int vale(const char *t, int n)
{
	u8 u[1200];
	int i;
	if (n < 0)
		n = (int)strlen(t);
	for (i = 0; i < n; i++)
		u[2 * i] = (u8)t[i], u[2 * i + 1] = 0;
	return nombre_vale(u, (u32)(2 * n));
}

/* (SM-17) una entrada de lista de carpeta (FILE_DIRECTORY_INFORMATION) con ese nombre (UTF-16, unidades) */
static u32 pon_entrada(u8 *b, u32 p, const u16 *nom, u32 n, int ultima)
{
	u32 l = 64 + 2 * n, i;
	l = (l + 7) & ~7u;
	memset(b + p, 0, l);
	if (!ultima)
		b[p] = (u8)l, b[p + 1] = (u8)(l >> 8);
	b[p + 60] = (u8)(2 * n), b[p + 61] = (u8)((2 * n) >> 8);
	for (i = 0; i < n; i++)
		b[p + 64 + 2 * i] = (u8)nom[i], b[p + 65 + 2 * i] = (u8)(nom[i] >> 8);
	return p + l;
}

static void pruebas_perdidos(void)
{
	static const u16 flecha[] = { 'n', 'o', 't', 'a', 0x2192, '.', 't', 'x', 't' };	/* «nota→.txt»: se enseña «nota_.txt» */
	static const u16 chino[] = { 'n', 'o', 't', 'a', 0x4E2D, '.', 't', 'x', 't' };		/* «nota中.txt»: también */
	static const u16 raya[] = { 'N', 'O', 'T', 'A', '_', '.', 'T', 'X', 'T' };		/* «NOTA_.TXT»: se llama así de verdad */
	static const u16 otro[] = { 'o', 't', 'r', 'o', '.', 't', 'x', 't' };
	static const u16 malo[] = { '.', '.', '\\', 'n', 'o', 't', 'a', '_', '.', 't', 'x', 't' };
	u8 *b = malloc(600), u[4];
	struct casa k;
	u32 n;

	u[0] = 0x92, u[1] = 0x21, u[2] = 'a', u[3] = 0;
	cierto("letras sin sitio (SM-17): «→a» lleva una; «ñ», «€» y «_» no; una pareja de fuera del plano básico, sí",
	       nombre_perdido(u, 4) && !nombre_perdido((const u8 *)"\xF1\0\xAC\x20_\0", 6) && nombre_perdido((const u8 *)"\x3D\xD8\x00\xDE", 4));
	/* solo el de la flecha: uno que se enseña así, y se sabe su nombre de verdad */
	n = pon_entrada(b, 0, otro, 8, 0);
	n = pon_entrada(b, n, flecha, 9, 1);
	memset(&k, 0, sizeof k);
	cierto("letras sin sitio: en la carpeta solo «nota→.txt»: «nota_.txt» es ese (uno, y su nombre de verdad en UTF-16)",
	       casa_lista(b, n, "nota_.txt", &k) == 0 && !k.literal && k.perdidos == 1 && k.n_real == 18 && k.real[8] == 0x92 && k.real[9] == 0x21);
	/* el de verdad y el de la flecha: dos (ambiguo) */
	n = pon_entrada(b, 0, raya, 9, 0);
	n = pon_entrada(b, n, flecha, 9, 1);
	memset(&k, 0, sizeof k);
	cierto("letras sin sitio: «NOTA_.TXT» de verdad y «nota→.txt»: uno literal y uno que se enseña igual (ambiguo para borrar)",
	       casa_lista(b, n, "nota_.txt", &k) == 0 && k.literal == 1 && k.perdidos == 1);
	/* dos que se enseñan igual, en dos listas seguidas (se suma) */
	n = pon_entrada(b, 0, flecha, 9, 1);
	memset(&k, 0, sizeof k);
	casa_lista(b, n, "nota_.txt", &k);
	n = pon_entrada(b, 0, chino, 9, 1);
	cierto("letras sin sitio: «nota→.txt» y «nota中.txt» en dos listas: dos que se enseñan igual; se guarda el primero",
	       casa_lista(b, n, "nota_.txt", &k) == 0 && !k.literal && k.perdidos == 2 && k.real[8] == 0x92);
	/* el que no vale (SM-9) no cuenta; otro nombre, tampoco; una lista rota, -1 */
	n = pon_entrada(b, 0, malo, 12, 0);
	n = pon_entrada(b, n, otro, 8, 1);
	memset(&k, 0, sizeof k);
	b[n - 16 + 0] = 0;
	cierto("letras sin sitio: un nombre que no vale (SM-9) no cuenta, ni otro nombre; y una lista que no cuadra se rechaza",
	       casa_lista(b, n, "nota_.txt", &k) == 0 && !k.literal && !k.perdidos && (b[60] = 0xFF, b[61] = 0xFF, casa_lista(b, n, "nota_.txt", &k)) == -1);
	free(b);
}

/* (SM-15, SM-18) el registro, con dos usuarios */
static void pruebas_registro(void)
{
	static u8 r[CABE_REG + 16];
	char l[MAX_LINEA_REG + 1];
	u32 n, i, lineas;

	registro_largo = 0;
	reg_pon(DE_TODOS, "arranque", 8);
	reg_pon(1, "Z: de Ana", 9);
	reg_pon(2, "Y: de Bea", 9);
	reg_pon(0x101, "X: del 257", 10);		/* (SM-18: el 257 no es el 1) */
	reg_pon(0x10000001u, "W: del grande", 13);
	n = reg_da(1, r, sizeof r);
	r[n] = 0;
	cierto("registro: Ana (1) ve lo suyo y lo de todos; nada de Bea, ni del 257, ni del 0x10000001",
	       !strcmp((char *)r, "arranque\r\nZ: de Ana\r\n"));
	n = reg_da(2, r, sizeof r);
	r[n] = 0;
	cierto("registro: Bea (2) ve lo suyo y lo de todos; nada de Ana", !strcmp((char *)r, "arranque\r\nY: de Bea\r\n"));
	n = reg_da(0x101, r, sizeof r);
	r[n] = 0;
	cierto("registro (SM-18): el usuario 257 ve lo suyo, no lo del 1 (el número entero, no un octeto)", !strcmp((char *)r, "arranque\r\nX: del 257\r\n"));
	n = reg_da(0, r, sizeof r);
	r[n] = 0;
	cierto("registro: el sistema (0) lo ve todo", !strcmp((char *)r, "arranque\r\nZ: de Ana\r\nY: de Bea\r\nX: del 257\r\nW: del grande\r\n"));
	n = reg_da(1, r, 12);
	cierto("registro: si no cabe, lo último (12 octetos: «: de Ana» y su fin de línea); con sitio 0, 1 y 2, eso y no más",
	       n == 12 && !memcmp(r, "\nZ: de Ana\r\n", 12) && reg_da(1, r, 0) == 0 && reg_da(1, r, 1) == 1 && r[0] == '\n' && reg_da(1, r, 2) == 2);
	/* lleno: miles de líneas largas de dos usuarios; nunca se sale, y cada uno sigue viendo solo lo suyo */
	memset(l, 'a', sizeof l);
	for (i = 0; i < 5000; i++) {
		l[0] = (char)('0' + i % 10);
		reg_pon(1 + i % 2, l, i % 7 == 0 ? MAX_LINEA_REG + 50 : 20 + i % 380);
		if (registro_largo > CABE_REG)
			break;
	}
	n = reg_da(1, r, sizeof r);
	for (lineas = 0, n = reg_da(2, r, sizeof r), n = n; n && lineas < n; lineas++)
		if (r[lineas] >= '0' && r[lineas] <= '9' && (lineas == 0 || r[lineas - 1] == '\n') && (r[lineas] - '0') % 2 == 0)
			break;		/* (una línea del usuario 1, que apunta los pares, en lo de Bea) */
	cierto("registro: 5.000 líneas (hasta la más larga) de dos usuarios: no se sale de su sitio y ninguno ve una línea del otro",
	       i == 5000 && registro_largo <= CABE_REG && n > 0 && lineas == n);
	registro_largo = 0;
}

static int hex_igual(const u8 *d, const char *h, int n)
{
	u8 e[64];
	return hex_a(h, e, sizeof e) == n && !memcmp(d, e, (size_t)n);
}

/* (SM-19) el pozo propio */
static void pruebas_pozo(void)
{
	struct pozo_smb p, q;
	u8 nuc[32], a[40], b[16], c[16], d[16], muerto[32];
	static u8 vistos[2000][8];
	int i, j, rep = 0;

	for (i = 0; i < 32; i++)
		nuc[i] = (u8)i;
	memset(&p, 0, sizeof p);
	pozo_saca(&p, nuc, 0x11223344, 0x55667788, a, 40);
	pozo_remueve(&p, "reto del servidor", 17);
	pozo_saca(&p, nuc, 0x11223344, 0x55667788, b, 16);
	cierto("pozo de SMB.BIN (SM-19): el vector (hecho aparte con hashlib de Python): 40 octetos, remover, 16 más",
	       hex_igual(a, "423f0d1af05f660a38b1e52eeada9217d209475b51c777e99e2abbaace8705d4a30286276fa0a835", 40) &&
	       hex_igual(b, "324e2abfb122d4b2ec25e95ddc7aa5e3", 16));
	/* el núcleo muerto (siempre ceros, sin ciclos ni tics): aun así no se repite nada */
	memset(muerto, 0, sizeof muerto);
	memset(&p, 0, sizeof p);
	for (i = 0; i < 2000; i++) {
		pozo_saca(&p, muerto, 0, 0, vistos[i], 8);
		for (j = 0; j < i; j++)
			if (!memcmp(vistos[i], vistos[j], 8))
				rep++;
	}
	cierto("pozo: con el azar del núcleo MUERTO (siempre ceros), 2.000 sacadas de 8 octetos: ninguna repetida (el contador y el estado)", rep == 0);
	/* dos arranques iguales con el núcleo muerto sacan lo mismo... hasta que un servidor dice algo distinto */
	memset(&p, 0, sizeof p), memset(&q, 0, sizeof q);
	pozo_saca(&p, muerto, 0, 0, b, 16), pozo_saca(&q, muerto, 0, 0, c, 16);
	pozo_remueve(&p, "reto A", 6), pozo_remueve(&q, "reto B", 6);
	pozo_saca(&p, muerto, 0, 0, a, 16), pozo_saca(&q, muerto, 0, 0, d, 16);
	cierto("pozo: dos arranques iguales con el núcleo muerto dan lo mismo; tras remover el reto de cada servidor, ya no", !memcmp(b, c, 16) && memcmp(a, d, 16) != 0);
	/* y lo ya sacado no vuelve aunque se remueva lo mismo otra vez */
	pozo_remueve(&p, "reto A", 6);
	pozo_saca(&p, muerto, 0, 0, c, 16);
	cierto("pozo: remover otra vez lo mismo no hace volver lo ya sacado", memcmp(a, c, 16) != 0 && memcmp(b, c, 16) != 0);
}

static void pruebas_nombres(void)
{
	static const char *const malos[] = { "", ".", "..", "...", "..\\X", "..\\..\\HISPA\\X.BIN", "A\\B", "a/b", "c:d", "con espacio final ", "punto.",
		"a*b", "a?b", "a\"b", "a<b", "a>b", "a|b", "\\x", "/x", "x\\", "a\001b", "a\037b", "a\177b", " ", "x. ", "x .", 0 };
	static const char *const buenos[] = { "a", "leeme.txt", "Carpeta con espacios", ".oculto", "..dos", "a.b.c", " empieza con espacio", "x~1.txt",
		"a'b", "a&b", "a(b)", "a[b]", "a{b}", "a;b", "a,b", "a=b", "a+b", "a%b", "a$b", "a#b", "a@b", "a!b", "a^b", "a`b", "a-b_c", 0 };
	char largo[300];
	u8 u[16];
	int i, m = 0, b = 0;

	for (i = 0; malos[i]; i++)
		if (vale(malos[i], -1)) {
			printf("   (pasa, y no debe: «%s»)\n", malos[i]);
			m++;
		}
	cierto("nombres del servidor: 26 que no se dan (vacío, «.», «..», con \\ / : * ? \" < > |, de control, acabados en espacio o punto)", m == 0 && i == 26);
	for (i = 0; buenos[i]; i++)
		if (!vale(buenos[i], -1)) {
			printf("   (no pasa, y debe: «%s»)\n", buenos[i]);
			b++;
		}
	cierto("nombres del servidor: 25 corrientes que sí se dan (puntos y espacios por dentro, «.oculto», signos que valen)", b == 0 && i == 25);
	cierto("nombres del servidor: un cero en medio («..» y un cero, «a», cero, «b») no se da", !vale("..\0x", 4) && !vale("a\0b", 3) && !vale("a\0", 2));
	memset(largo, 'a', sizeof largo);
	cierto("nombres del servidor: 255 letras se dan; 256 no (no cabría entero); el largo impar tampoco", vale(largo, 255) && !vale(largo, 256) &&
	       !nombre_vale((const u8 *)"a\0b", 3));
	/* con acentos, la eñe y lo que no está en la 437 (se da, con «_»): U+00F1, U+20AC, y una pareja */
	u[0] = 0xF1, u[1] = 0, u[2] = 'a', u[3] = 0;
	i = nombre_vale(u, 4);
	u[0] = 0xAC, u[1] = 0x20, u[2] = 'a', u[3] = 0;
	i += nombre_vale(u, 4);
	u[0] = 0x3D, u[1] = 0xD8, u[2] = 0x00, u[3] = 0xDE, u[4] = 'a', u[5] = 0;
	i += nombre_vale(u, 6);
	/* las barras «anchas» de Unicode (U+FF3C, U+2215, U+FF0F, U+FF1A) no son barras: van a «_» */
	u[0] = 0x3C, u[1] = 0xFF, u[2] = 'a', u[3] = 0;
	i += nombre_vale(u, 4) && a_437(0xFF3C) == '_' && a_437(0x2215) == '_' && a_437(0xFF0F) == '_' && a_437(0xFF1A) == '_';
	cierto("nombres del servidor: la eñe, el euro y lo de fuera del plano básico se dan; las barras anchas de Unicode no son barras", i == 4);
}

/* un CHALLENGE con «ninfo» octetos de información del destino (con la hora
 * del servidor, o sin ella, y un AV de relleno), dentro de SPNEGO: da su
 * largo. cab: 56 (con la versión) o 48 (sin ella) */
static u32 reto_grande(u8 *d, u32 ninfo, int con_hora, u32 cab)
{
	static u8 m[2048];
	u32 k = cab, n = 0, relleno;

	memset(m, 0, sizeof m);
	memcpy(m, "NTLMSSP", 8);
	m[8] = 2;
	m[12] = 0, m[14] = 0, m[16] = (u8)cab;		/* TargetName: vacío */
	m[20] = 0x15, m[21] = 0x82, m[22] = 0x8a, m[23] = 0xe2;
	memcpy(m + 24, "\1\2\3\4\5\6\7\10", 8);
	m[40] = (u8)ninfo, m[41] = (u8)(ninfo >> 8), m[42] = m[40], m[43] = m[41], m[44] = (u8)cab;
	if (con_hora) {
		m[k] = 7, m[k + 2] = 8;
		memset(m + k + 4, 0x11, 8);
		k += 12;
	}
	relleno = cab + ninfo - k - 8;		/* (su cabecera de 4 y el final de 4) */
	m[k] = 3, m[k + 2] = (u8)relleno, m[k + 3] = (u8)(relleno >> 8);
	memset(m + k + 4, 'x', relleno);
	k += 4 + relleno + 4;
	d[n++] = 0xa1, d[n++] = 0x82, d[n++] = (u8)((k + 17) >> 8), d[n++] = (u8)(k + 17);
	d[n++] = 0x30, d[n++] = 0x82, d[n++] = (u8)((k + 13) >> 8), d[n++] = (u8)(k + 13);
	d[n++] = 0xa0, d[n++] = 3, d[n++] = 0x0a, d[n++] = 1, d[n++] = 1;
	d[n++] = 0xa2, d[n++] = 0x82, d[n++] = (u8)((k + 4) >> 8), d[n++] = (u8)(k + 4);
	d[n++] = 0x04, d[n++] = 0x82, d[n++] = (u8)(k >> 8), d[n++] = (u8)k;
	memcpy(d + n, m, k);
	return n + k;
}

static int autentica_con(u32 ninfo, int con_hora, u32 cab, const char *usuario, const char *spn, u8 *tok, u32 cabe)
{
	static struct ntlm nt;
	static u8 resp[2200];
	u8 h[16] = { 0 };
	u32 n = reto_grande(resp, ninfo, con_hora, cab);

	memset(&nt, 0, sizeof nt);
	spnego_inicio(&nt, tok, cabe);
	return spnego_autentica(&nt, resp, n, usuario, "DOM", h, "HISPA", spn, 0, azar_fijo, tok, cabe);
}

static void pruebas_av(void)
{
	/* «cifs/» y 74 letras: 79, lo más largo que hace smb2.c (su spn[80]) */
	static const char SPN79[] = "cifs/abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuv";
	static char spn100[101], spn101[102], largo[300];
	static u8 tok[3000];
	u32 i, mal_n = 0, ult_bien = 0, prim_mal = 0, bien_n = 0;
	int r;

	printf("== NTLM: el sitio de los AV_PAIR del reto (SM-6) ==\n");
	memset(spn100, 's', 100);
	memset(spn101, 's', 101);
	memset(largo, 'u', 299);
	r = autentica_con(1332, 1, 56, "usuario", SPN79, tok, sizeof tok);
	cierto("un reto con 1.332 octetos de AV y un SPN de 79 letras: se rechaza (no cabe), sin escribir fuera", r == NTLM_RETO_GRANDE);
	/* de 1.200 a 1.400, uno a uno: con la hora y el SPN de 79 letras el
	 * cliente añade 8 + 4 + 158 + 4 = 174; caben 1.400: los AV del
	 * servidor (sin su final de 4), hasta 1.226: la información, hasta 1.230 */
	for (i = 1200; i <= 1400; i++) {
		r = autentica_con(i, 1, 56, "usuario", SPN79, tok, sizeof tok);
		if (r > 0) {
			bien_n++, ult_bien = i;
		} else if (r == NTLM_RETO_GRANDE) {
			if (!prim_mal)
				prim_mal = i;
		} else {
			mal_n++;
		}
	}
	cierto("AV de 1.200 a 1.400 (con hora, SPN de 79): o entra o «no cabe», nunca otra cosa", mal_n == 0);
	cierto("la raya, donde dicen las cuentas: 1.230 entra y 1.231 no", ult_bien == 1230 && prim_mal == 1231 && bien_n == 31);
	/* sin la hora no se añade MsvAvFlags (8 menos): hasta 1.238 */
	cierto("sin la hora del servidor (8 menos): 1.238 entra y 1.239 no",
	       autentica_con(1238, 0, 56, "usuario", SPN79, tok, sizeof tok) > 0 &&
	       autentica_con(1239, 0, 56, "usuario", SPN79, tok, sizeof tok) == NTLM_RETO_GRANDE);
	/* sin SPN: 8 + 4 = 12: hasta 1.388 de AV, 1.392 de información */
	cierto("sin SPN (solo las banderas y el final): 1.392 entra y 1.393 no",
	       autentica_con(1392, 1, 56, "usuario", "", tok, sizeof tok) > 0 &&
	       autentica_con(1393, 1, 56, "usuario", "", tok, sizeof tok) == NTLM_RETO_GRANDE);
	cierto("el SPN más largo que se admite (100 letras): 1.188 entra y 1.189 no",
	       autentica_con(1188, 1, 56, "usuario", spn100, tok, sizeof tok) > 0 &&
	       autentica_con(1189, 1, 56, "usuario", spn100, tok, sizeof tok) == NTLM_RETO_GRANDE);
	cierto("un AV de 2.000 octetos (el reto entero, 2.048): se rechaza",
	       autentica_con(2000, 1, 48, "usuario", SPN79, tok, sizeof tok) == NTLM_RETO_GRANDE);
	cierto("y lo mismo sin usuario (anónimo): 1.404 entra (no se añade nada) y 2.000 no",
	       autentica_con(1404, 1, 56, "", SPN79, tok, sizeof tok) > 0 &&
	       autentica_con(2000, 1, 48, "", SPN79, tok, sizeof tok) == NTLM_RETO_GRANDE);
	/* lo del cliente tampoco se recorta en silencio */
	cierto("un SPN de 101 letras, un usuario de 129, un dominio de 65 o un equipo de 33: «no cabe» (nada se recorta)",
	       autentica_con(100, 1, 56, "usuario", spn101, tok, sizeof tok) == NTLM_NO_CABE &&
	       autentica_con(100, 1, 56, largo + 299 - 129, "", tok, sizeof tok) == NTLM_NO_CABE);
	{
		static struct ntlm nt;
		static u8 resp[2200];
		u8 h[16] = { 0 };
		u32 n = reto_grande(resp, 100, 1, 56);
		int a, b, c;
		memset(&nt, 0, sizeof nt);
		spnego_inicio(&nt, tok, sizeof tok);
		a = spnego_autentica(&nt, resp, n, "u", largo + 299 - 65, h, "HISPA", "", 0, azar_fijo, tok, sizeof tok);
		b = spnego_autentica(&nt, resp, n, "u", "DOM", h, largo + 299 - 33, "", 0, azar_fijo, tok, sizeof tok);
		c = spnego_autentica(&nt, resp, n, largo + 299 - 128, largo + 299 - 64, h, largo + 299 - 32, spn100, 0, azar_fijo, tok, sizeof tok);
		cierto("el dominio de 65 y el equipo de 33, «no cabe»; con todo al tope (128, 64, 32 y 100), entra", a == NTLM_NO_CABE && b == NTLM_NO_CABE && c > 0);
	}
	/* lo más grande que puede salir: todo al tope y los AV justos (1.188 + 212 = 1.400) */
	{
		static struct ntlm nt;
		static u8 resp[2200];
		u8 h[16] = { 0 };
		u32 n = reto_grande(resp, 1188, 1, 56);
		memset(&nt, 0, sizeof nt);
		spnego_inicio(&nt, tok, sizeof tok);
		r = spnego_autentica(&nt, resp, n, largo + 299 - 128, largo + 299 - 64, h, largo + 299 - 32, spn100, 0, azar_fijo, tok, sizeof tok);
		/* AUTHENTICATE 88 + 128 + 256 + 64 + 24 + (16 + 28 + 1.400 + 4) + 16 = 2.024; con SPNEGO, 2.024 + 16 + 20 */
		cierto("el mensaje más grande posible: 2.024 de AUTHENTICATE (2.060 con SPNEGO), y cabe", r == 2060);
		memset(&nt, 0, sizeof nt);
		spnego_inicio(&nt, tok, sizeof tok);
		cierto("y si quien llama no da sitio (2.059), «no cabe»",
		       spnego_autentica(&nt, resp, n, largo + 299 - 128, largo + 299 - 64, h, largo + 299 - 32, spn100, 0, azar_fijo, tok, 2059) == NTLM_NO_CABE);
	}
	{
		static char clave[300];
		u8 h[16];
		memset(clave, 'c', 257);
		cierto("una contraseña de 256 letras se resume; una de 257, «no cabe» (no se recorta)",
		       ntlm_hash_nt(clave, 256, h) == 0 && ntlm_hash_nt(clave, 257, h) == NTLM_NO_CABE);
	}
}

/* SMB 3.1.1: la cadena de la preautenticación y la firma (apéndice B del blog) */
static void pruebas_smb311(void)
{
	unsigned char h[64], z[64], p[2048], clave[16], firma[16], sk[16];
	int n;

	printf("== SMB 3.1.1: preautenticación y firma (Microsoft, apéndice B) ==\n");
	memset(z, 0, 64);
	n = hex_a("FE534D4240000100000000000000800000000000000000000100000000000000FFFE000000000000"
		  "00000000000000000000000000000000000000000000000024000500000000003F0000004C3DB6FB"
		  "51377A45AB915E5700F9D91B70000000010000000202100200030203110300000100260000000000"
		  "010020000100E2D024DB75ED67B6323EDB6BD24FC4C97ECD893481CE1BEFDBD1DE3D09DF9DB5", p, sizeof p);
	sha512_dos(z, 64, p, n, h);
	compara("SHA-512 de ceros y el NEGOTIATE", h, "EF7D572595297374B39788024797DAA020D66D3DF9D3A893CF2CA0442AEE16C6C154F1BC185CAF3F660139347B9C4CA231161CA8A16073F058B5422045DE7C65");
	hex_a("CB3320852ED35231F1087E6A4828C129384F7041005FF76543B46B1590574300B376771109C29903D0A5E6EB124A3BCA8DD9CF0FBF2EF60F2FED746A70CE0533", h, 64);
	hex_a("A8B3FCB8C96884BA9126132AE5B076AF", clave, 16);
	kdf_smb3(clave, "SMBSigningKey\0", 14, h, 64, sk);
	compara("SigningKey = SMB3KDF(SessionKey, \"SMBSigningKey\", hash)", sk, "5756AC382298721282D4D9F61CF1195F");
	n = hex_a("FE534D4240000100000000000100800009000000000000000300000000000000FFFE000000000000"
		  "0D000000001C0000BCE812303D9BCD5D3295EF0572553AEB0900000048001D00A11B3019A0030A01"
		  "00A31204100100000017DD19D27E10A55D00000000", p, sizeof p);
	memset(p + 48, 0, 16);
	aes_cmac(sk, p, n, firma);
	compara("la firma AES-CMAC de la última respuesta de SESSION_SETUP", firma, "BCE812303D9BCD5D3295EF0572553AEB");
	/* apéndice A.2 */
	hex_a("BD57317658D28E7599C2491165F5D6FB36AD0AD65833774A6684D07F83EF2EBAB8726C1D76704AF325285A70FCBAD053F39EF4C031AE67C56006C50C6D349EC6", h, 64);
	hex_a("FD67875E7DF37605F5A9D226991A8782", clave, 16);
	kdf_smb3(clave, "SMBSigningKey\0", 14, h, 64, sk);
	compara("SigningKey del apéndice A.2", sk, "D9AE56D84460F692E15673D7AC357904");
	n = hex_a("FE534D4240000100000000000100800009000000000000000300000000000000FFFE000000000000"
		  "090000000010000021AC4DB12F2F6431207BA653FB805C290900000048001D00A11B3019A0030A01"
		  "00A312041001000000F19063CADAA8BE2100000000", p, sizeof p);
	memset(p + 48, 0, 16);
	aes_cmac(sk, p, n, firma);
	compara("y su firma", firma, "21AC4DB12F2F6431207BA653FB805C29");
}

int main(void)
{
	pruebas_cripto();
	pruebas_ntlm();
	pruebas_av();
	pruebas_nombres();
	pruebas_perdidos();
	pruebas_registro();
	pruebas_pozo();
	pruebas_smb311();
	printf("== vectores: %d bien, %d mal ==\n", bien, mal);
	return mal != 0;
}
