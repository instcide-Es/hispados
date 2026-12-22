/* vectores.c - SMB.BIN en el anfitrión: la criptografía, NTLMv2 y la firma de
 * SMB 3.1.1 con los vectores oficiales:
 *   MD4: RFC 1320 A.5; MD5: RFC 1321 A.5; HMAC-MD5: RFC 2104 (y RFC 2202);
 *   AES-CMAC: RFC 4493 4; AES-CCM: RFC 3610 8 (paquete 1); AES-GCM: los
 *   casos 1 a 4 de «The Galois/Counter Mode of Operation» (McGrew y Viega);
 *   NTLMv2: [MS-NLMP] 4.2.4 (y 4.2.1, los valores comunes);
 *   SMB 3.1.1: los vectores de «SMB 3.1.1 Pre-authentication integrity in
 *   Windows 10» (Microsoft Open Specifications, apéndices A.2 y B): la
 *   cadena SHA-512, la clave de firma y la firma AES-CMAC de la última
 *   respuesta de SESSION_SETUP.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "comun.h"
#include "../cripto.h"
#include "../ntlm.h"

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
	pruebas_smb311();
	printf("== vectores: %d bien, %d mal ==\n", bien, mal);
	return mal != 0;
}
