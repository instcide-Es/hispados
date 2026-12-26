/* firma.c - SHA-512 (FIPS 180-4) y la comprobación de una firma Ed25519
 * «pura» (RFC 8032, 5.1.7) para la carga por red firmada de Hispa-ARM (0.0.7).
 *
 * Es el utils/firma/cripto16.c de la familia (el de ACTUALIZAR de Hispa-386,
 * GPL-2.0+, ya probado con los vectores de la RFC 8032 y de NIST) llevado a
 * aarch64. Las cuentas de la curva son las de TweetNaCl (dominio público:
 * Bernstein, van Gastel, Janssen, Lange, Schwabe, Smetsers). Lo que cambia
 * del porte:
 *  - TIPOS DE ANCHO FIJO en todas las cuentas (u8, u32, u64, i64 de
 *    hispa.h): allí «int» y «long» no miden lo que aquí; los «int» que
 *    quedan son solo índices de bucles (de 0 a 255);
 *  - M() multiplica en 64 bits enteros (allí recortaba cada factor a 32
 *    para usar un solo imul del 386);
 *  - SHA-512 con su estado en una estructura (no en variables globales), el
 *    largo en 64 bits y los bloques enteros leídos del mensaje sin copiar;
 *  - el mensaje llega en trozos (etiqueta, cabecera, imagen);
 *  - más estricta: la clave pública tiene que venir en su codificación
 *    canónica (y < 2^255-19; x = 0 con el bit de signo puesto no vale),
 *    además de S < L y de comparar R por su codificación, que ya estaban;
 *  - la autocomprobación (K-9 de la auditoría).
 * Solo comprueba: en la placa no hay nada secreto, así que no hace falta
 * tiempo constante. Sin divisiones ni coma flotante ni __int128: no pide
 * nada de libgcc. No toca el hierro: se prueba en el anfitrión con
 * -fsanitize=address,undefined (pruebas_firma.c) y se compara allí con
 * cripto16.c caso por caso.
 *
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "firma.h"

typedef i64 gf[16];

static const u64 K512[80] = {
    0x428A2F98D728AE22ULL, 0x7137449123EF65CDULL, 0xB5C0FBCFEC4D3B2FULL, 0xE9B5DBA58189DBBCULL,
    0x3956C25BF348B538ULL, 0x59F111F1B605D019ULL, 0x923F82A4AF194F9BULL, 0xAB1C5ED5DA6D8118ULL,
    0xD807AA98A3030242ULL, 0x12835B0145706FBEULL, 0x243185BE4EE4B28CULL, 0x550C7DC3D5FFB4E2ULL,
    0x72BE5D74F27B896FULL, 0x80DEB1FE3B1696B1ULL, 0x9BDC06A725C71235ULL, 0xC19BF174CF692694ULL,
    0xE49B69C19EF14AD2ULL, 0xEFBE4786384F25E3ULL, 0x0FC19DC68B8CD5B5ULL, 0x240CA1CC77AC9C65ULL,
    0x2DE92C6F592B0275ULL, 0x4A7484AA6EA6E483ULL, 0x5CB0A9DCBD41FBD4ULL, 0x76F988DA831153B5ULL,
    0x983E5152EE66DFABULL, 0xA831C66D2DB43210ULL, 0xB00327C898FB213FULL, 0xBF597FC7BEEF0EE4ULL,
    0xC6E00BF33DA88FC2ULL, 0xD5A79147930AA725ULL, 0x06CA6351E003826FULL, 0x142929670A0E6E70ULL,
    0x27B70A8546D22FFCULL, 0x2E1B21385C26C926ULL, 0x4D2C6DFC5AC42AEDULL, 0x53380D139D95B3DFULL,
    0x650A73548BAF63DEULL, 0x766A0ABB3C77B2A8ULL, 0x81C2C92E47EDAEE6ULL, 0x92722C851482353BULL,
    0xA2BFE8A14CF10364ULL, 0xA81A664BBC423001ULL, 0xC24B8B70D0F89791ULL, 0xC76C51A30654BE30ULL,
    0xD192E819D6EF5218ULL, 0xD69906245565A910ULL, 0xF40E35855771202AULL, 0x106AA07032BBD1B8ULL,
    0x19A4C116B8D2D0C8ULL, 0x1E376C085141AB53ULL, 0x2748774CDF8EEB99ULL, 0x34B0BCB5E19B48A8ULL,
    0x391C0CB3C5C95A63ULL, 0x4ED8AA4AE3418ACBULL, 0x5B9CCA4F7763E373ULL, 0x682E6FF3D6B2B8A3ULL,
    0x748F82EE5DEFB2FCULL, 0x78A5636F43172F60ULL, 0x84C87814A1F0AB72ULL, 0x8CC702081A6439ECULL,
    0x90BEFFFA23631E28ULL, 0xA4506CEBDE82BDE9ULL, 0xBEF9A3F7B2C67915ULL, 0xC67178F2E372532BULL,
    0xCA273ECEEA26619CULL, 0xD186B8C721C0C207ULL, 0xEADA7DD6CDE0EB1EULL, 0xF57D4F7FEE6ED178ULL,
    0x06F067AA72176FBAULL, 0x0A637DC5A2C898A6ULL, 0x113F9804BEF90DAEULL, 0x1B710B35131C471BULL,
    0x28DB77F523047D84ULL, 0x32CAAB7B40C72493ULL, 0x3C9EBE0A15C9BEBCULL, 0x431D67C49C100D4CULL,
    0x4CC5D4BECB3E42B6ULL, 0x597F299CFC657E2AULL, 0x5FCB6FAB3AD6FAECULL, 0x6C44198C4A475817ULL,
};
static const u64 H512[8] = {
    0x6A09E667F3BCC908ULL, 0xBB67AE8584CAA73BULL, 0x3C6EF372FE94F82BULL, 0xA54FF53A5F1D36F1ULL,
    0x510E527FADE682D1ULL, 0x9B05688C2B3E6C1FULL, 0x1F83D9ABFB41BD6BULL, 0x5BE0CD19137E2179ULL,
};

/* ---------------------------------------------------------------------------
 *  SHA-512 por trozos
 * --------------------------------------------------------------------------- */
#define ROR64(x, n) (((x) >> (n)) | ((x) << (64 - (n))))

static void s5_bloque(Sha512 *s, const u8 *p)
{
    u64 w[80], v[8], t1, t2;
    int i, j;
    for (i = 0; i < 16; i++) {
        u64 x = 0;
        for (j = 0; j < 8; j++) x = (x << 8) | p[8*i+j];
        w[i] = x;
    }
    for (i = 16; i < 80; i++) {
        u64 s0 = ROR64(w[i-15], 1) ^ ROR64(w[i-15], 8) ^ (w[i-15] >> 7);
        u64 s1 = ROR64(w[i-2], 19) ^ ROR64(w[i-2], 61) ^ (w[i-2] >> 6);
        w[i] = w[i-16] + s0 + w[i-7] + s1;
    }
    for (i = 0; i < 8; i++) v[i] = s->h[i];
    for (i = 0; i < 80; i++) {
        t1 = v[7] + (ROR64(v[4], 14) ^ ROR64(v[4], 18) ^ ROR64(v[4], 41)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K512[i] + w[i];
        t2 = (ROR64(v[0], 28) ^ ROR64(v[0], 34) ^ ROR64(v[0], 39)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        v[7] = v[6]; v[6] = v[5]; v[5] = v[4]; v[4] = v[3] + t1;
        v[3] = v[2]; v[2] = v[1]; v[1] = v[0]; v[0] = t1 + t2;
    }
    for (i = 0; i < 8; i++) s->h[i] += v[i];
}

void sha512_inicia(Sha512 *s)
{
    int i;
    for (i = 0; i < 8; i++) s->h[i] = H512[i];
    s->en = 0;
    s->tot = 0;
}

void sha512_mas(Sha512 *s, const u8 *p, usize n)
{
    s->tot += n;
    while (n) {
        if (s->en == 0 && n >= 128) {       /* un bloque entero: sin copiarlo */
            s5_bloque(s, p);
            p += 128;
            n -= 128;
            continue;
        }
        s->blq[s->en++] = *p++;
        n--;
        if (s->en == 128) { s5_bloque(s, s->blq); s->en = 0; }
    }
}

void sha512_fin(Sha512 *s, u8 out[64])
{
    u64 bits = s->tot << 3, alta = s->tot >> 61;
    int i;
    s->blq[s->en++] = 0x80;
    if (s->en > 112) {
        while (s->en < 128) s->blq[s->en++] = 0;
        s5_bloque(s, s->blq);
        s->en = 0;
    }
    while (s->en < 112) s->blq[s->en++] = 0;
    for (i = 0; i < 8; i++) {
        s->blq[112 + i] = (u8)(alta >> (56 - 8 * i));
        s->blq[120 + i] = (u8)(bits >> (56 - 8 * i));
    }
    s5_bloque(s, s->blq);
    for (i = 0; i < 64; i++) out[i] = (u8)(s->h[i/8] >> (56 - 8*(i%8)));
}

/* ---------------------------------------------------------------------------
 *  La curva (TweetNaCl)
 * --------------------------------------------------------------------------- */
static const gf gf0;
static const gf gf1 = {1};
static const gf D = {0x78a3, 0x1359, 0x4dca, 0x75eb, 0xd8ab, 0x4141, 0x0a4d, 0x0070,
                     0xe898, 0x7779, 0x4079, 0x8cc7, 0xfe73, 0x2b6f, 0x6cee, 0x5203};
static const gf D2 = {0xf159, 0x26b2, 0x9b94, 0xebd6, 0xb156, 0x8283, 0x149a, 0x00e0,
                      0xd130, 0xeef3, 0x80f2, 0x198e, 0xfce7, 0x56df, 0xd9dc, 0x2406};
static const gf X = {0xd51a, 0x8f25, 0x2d60, 0xc956, 0xa7b2, 0x9525, 0xc760, 0x692c,
                     0xdc5c, 0xfdd6, 0xe231, 0xc0a4, 0x53fe, 0xcd6e, 0x36d3, 0x2169};
static const gf Y = {0x6658, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666,
                     0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666};
static const gf I = {0xa0b0, 0x4a0e, 0x1b27, 0xc4ee, 0xe478, 0xad2f, 0x1806, 0x2f43,
                     0xd7a7, 0x3dfb, 0x0099, 0x2b4d, 0xdf0b, 0x4fc1, 0x2480, 0x2b83};

static void set25519(gf r, const gf a)
{
    int i;
    for (i = 0; i < 16; i++) r[i] = a[i];
}

static void car25519(gf o)
{
    int i;
    i64 c;
    for (i = 0; i < 16; i++) {
        o[i] += 65536;
        c = o[i] >> 16;
        if (i < 15) o[i+1] += c - 1;
        else o[0] += 38 * (c - 1);
        o[i] -= c * 65536;
    }
}

static void sel25519(gf p, gf q, int b)
{
    i64 t, c = ~((i64)b - 1);
    int i;
    for (i = 0; i < 16; i++) {
        t = c & (p[i] ^ q[i]);
        p[i] ^= t;
        q[i] ^= t;
    }
}

static void pack25519(u8 *o, const gf n)
{
    int i, j, b;
    gf m, t;
    for (i = 0; i < 16; i++) t[i] = n[i];
    car25519(t);
    car25519(t);
    car25519(t);
    for (j = 0; j < 2; j++) {
        m[0] = t[0] - 0xffed;
        for (i = 1; i < 15; i++) {
            m[i] = t[i] - 0xffff - ((m[i-1] >> 16) & 1);
            m[i-1] &= 0xffff;
        }
        m[15] = t[15] - 0x7fff - ((m[14] >> 16) & 1);
        b = (int)((m[15] >> 16) & 1);
        m[14] &= 0xffff;
        sel25519(t, m, 1 - b);
    }
    for (i = 0; i < 16; i++) {
        o[2*i] = (u8)(t[i] & 0xff);
        o[2*i+1] = (u8)(t[i] >> 8);
    }
}

static int mismos(const u8 *x, const u8 *y, int n)
{
    u8 d = 0;
    int i;
    for (i = 0; i < n; i++) d |= x[i] ^ y[i];
    return d == 0;
}

static int neq25519(const gf a, const gf b)
{
    u8 c[32], d[32];
    pack25519(c, a);
    pack25519(d, b);
    return !mismos(c, d, 32);
}

static u8 par25519(const gf a)
{
    u8 d[32];
    pack25519(d, a);
    return d[0] & 1;
}

static void unpack25519(gf o, const u8 *n)
{
    int i;
    for (i = 0; i < 16; i++) o[i] = n[2*i] + ((i64)n[2*i+1] << 8);
    o[15] &= 0x7fff;
}

static void A(gf o, const gf a, const gf b)
{
    int i;
    for (i = 0; i < 16; i++) o[i] = a[i] + b[i];
}

static void Z(gf o, const gf a, const gf b)
{
    int i;
    for (i = 0; i < 16; i++) o[i] = a[i] - b[i];
}

/* cada trozo que entra cabe de sobra en 32 bits (sale de car25519, o es la
   suma o la resta de dos así) y el producto se hace en 64 bits con signo:
   16 productos de menos de 2^53 sumados no se salen (TweetNaCl). En
   cripto16.c (386) cada factor se recortaba a 32 bits para usar un solo
   imul; aquí, con registros de 64, no hace falta recortar nada. */
static void M(gf o, const gf a, const gf b)
{
    i64 t[31];
    int i, j;
    for (i = 0; i < 31; i++) t[i] = 0;
    for (i = 0; i < 16; i++)
        for (j = 0; j < 16; j++) t[i+j] += a[i] * b[j];
    for (i = 0; i < 15; i++) t[i] += 38 * t[i+16];
    for (i = 0; i < 16; i++) o[i] = t[i];
    car25519(o);
    car25519(o);
}

static void S(gf o, const gf a)
{
    M(o, a, a);
}

static void inv25519(gf o, const gf i)
{
    gf c;
    int a;
    for (a = 0; a < 16; a++) c[a] = i[a];
    for (a = 253; a >= 0; a--) {
        S(c, c);
        if (a != 2 && a != 4) M(c, c, i);
    }
    for (a = 0; a < 16; a++) o[a] = c[a];
}

static void pow2523(gf o, const gf i)
{
    gf c;
    int a;
    for (a = 0; a < 16; a++) c[a] = i[a];
    for (a = 250; a >= 0; a--) {
        S(c, c);
        if (a != 1) M(c, c, i);
    }
    for (a = 0; a < 16; a++) o[a] = c[a];
}

static void suma(gf p[4], gf q[4])
{
    gf a, b, c, d, t, e, f, g, h;
    Z(a, p[1], p[0]);
    Z(t, q[1], q[0]);
    M(a, a, t);
    A(b, p[0], p[1]);
    A(t, q[0], q[1]);
    M(b, b, t);
    M(c, p[3], q[3]);
    M(c, c, D2);
    M(d, p[2], q[2]);
    A(d, d, d);
    Z(e, b, a);
    Z(f, d, c);
    A(g, d, c);
    A(h, b, a);
    M(p[0], e, f);
    M(p[1], h, g);
    M(p[2], g, f);
    M(p[3], e, h);
}

static void cswap(gf p[4], gf q[4], u8 b)
{
    int i;
    for (i = 0; i < 4; i++) sel25519(p[i], q[i], b);
}

static void pack(u8 *r, gf p[4])
{
    gf tx, ty, zi;
    inv25519(zi, p[2]);
    M(tx, p[0], zi);
    M(ty, p[1], zi);
    pack25519(r, ty);
    r[31] ^= par25519(tx) << 7;
}

static void scalarmult(gf p[4], gf q[4], const u8 *s)
{
    int i;
    set25519(p[0], gf0);
    set25519(p[1], gf1);
    set25519(p[2], gf1);
    set25519(p[3], gf0);
    for (i = 255; i >= 0; --i) {
        u8 b = (s[i/8] >> (i & 7)) & 1;
        cswap(p, q, b);
        suma(q, p);
        suma(p, p);
        cswap(p, q, b);
    }
}

static void scalarbase(gf p[4], const u8 *s)
{
    gf q[4];
    set25519(q[0], X);
    set25519(q[1], Y);
    set25519(q[2], gf1);
    M(q[3], X, Y);
    scalarmult(p, q, s);
}

static const i64 L[32] = {0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58,
                          0xd6, 0x9c, 0xf7, 0xa2, 0xde, 0xf9, 0xde, 0x14,
                          0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x10};

static void modL(u8 *r, i64 x[64])
{
    i64 carry;
    int i, j;
    for (i = 63; i >= 32; --i) {
        carry = 0;
        for (j = i - 32; j < i - 12; ++j) {
            x[j] += carry - 16 * x[i] * L[j - (i - 32)];
            carry = (x[j] + 128) >> 8;
            x[j] -= carry * 256;
        }
        x[j] += carry;
        x[i] = 0;
    }
    carry = 0;
    for (j = 0; j < 32; j++) {
        x[j] += carry - (x[31] >> 4) * L[j];
        carry = x[j] >> 8;
        x[j] &= 255;
    }
    for (j = 0; j < 32; j++) x[j] -= carry * L[j];
    for (i = 0; i < 32; i++) {
        x[i+1] += x[i] >> 8;
        r[i] = (u8)(x[i] & 255);
    }
}

static void reduce(u8 *r)
{
    i64 x[64];
    int i;
    for (i = 0; i < 64; i++) x[i] = r[i];
    for (i = 0; i < 64; i++) r[i] = 0;
    modL(r, x);
}

static int unpackneg(gf r[4], const u8 p[32])
{
    gf t, chk, num, den, den2, den4, den6;
    set25519(r[2], gf1);
    unpack25519(r[1], p);
    S(num, r[1]);
    M(den, num, D);
    Z(num, num, r[2]);
    A(den, r[2], den);
    S(den2, den);
    S(den4, den2);
    M(den6, den4, den2);
    M(t, den6, num);
    M(t, t, den);
    pow2523(t, t);
    M(t, t, num);
    M(t, t, den);
    M(t, t, den);
    M(r[0], t, den);
    S(chk, r[0]);
    M(chk, chk, den);
    if (neq25519(chk, num)) M(r[0], r[0], I);
    S(chk, r[0]);
    M(chk, chk, den);
    if (neq25519(chk, num)) return -1;
    if (par25519(r[0]) == (p[31] >> 7)) Z(r[0], gf0, r[0]);
    M(r[3], r[0], r[1]);
    return 0;
}

/* S < L (RFC 8032, 5.1.7: si no, la firma no vale; así no hay dos firmas
   buenas para lo mismo) */
static int s_menor_que_l(const u8 *s)
{
    int i;
    for (i = 31; i >= 0; i--) {
        if (s[i] < (u8)L[i]) return 1;
        if (s[i] > (u8)L[i]) return 0;
    }
    return 0;           /* igual a L: no vale */
}

/* la codificación canónica de un punto (RFC 8032, 5.1.3): la «y» (los 255
   bits bajos) tiene que ser menor que p = 2^255 - 19 */
static int y_canonica(const u8 p[32])
{
    int i;
    if ((p[31] & 0x7f) != 0x7f) return 1;
    for (i = 30; i >= 1; i--)
        if (p[i] != 0xff) return 1;
    return p[0] < 0xed;
}

int ed25519_comprueba(const u8 firma[64], const u8 publica[32], const FirmaTrozo *tr, int nt)
{
    gf p[4], q[4];
    u8 t[32], h[64], cero[32];
    Sha512 s;
    int i;
    if (!s_menor_que_l(firma + 32)) return 0;
    if (!y_canonica(publica)) return 0;
    if (unpackneg(q, publica)) return 0;
    /* x = 0 con el bit de signo puesto: no es una codificación válida
       (RFC 8032, 5.1.3, paso 4) */
    pack25519(t, q[0]);
    for (i = 0; i < 32; i++) cero[i] = 0;
    if (mismos(t, cero, 32) && (publica[31] >> 7)) return 0;
    sha512_inicia(&s);
    sha512_mas(&s, firma, 32);
    sha512_mas(&s, publica, 32);
    for (i = 0; i < nt; i++)
        if (tr[i].n) sha512_mas(&s, tr[i].p, tr[i].n);
    sha512_fin(&s, h);
    reduce(h);
    scalarmult(p, q, h);
    scalarbase(q, firma + 32);
    suma(p, q);
    pack(t, p);
    return mismos(firma, t, 32);
}

/* ---------------------------------------------------------------------------
 *  K-9: la autocomprobación (el TEST 1 de la RFC 8032, 7.1: mensaje vacío)
 * --------------------------------------------------------------------------- */
static const u8 rfc1_publica[32] = {
    0xd7, 0x5a, 0x98, 0x01, 0x82, 0xb1, 0x0a, 0xb7, 0xd5, 0x4b, 0xfe, 0xd3, 0xc9, 0x64, 0x07, 0x3a,
    0x0e, 0xe1, 0x72, 0xf3, 0xda, 0xa6, 0x23, 0x25, 0xaf, 0x02, 0x1a, 0x68, 0xf7, 0x07, 0x51, 0x1a,
};
static const u8 rfc1_firma[64] = {
    0xe5, 0x56, 0x43, 0x00, 0xc3, 0x60, 0xac, 0x72, 0x90, 0x86, 0xe2, 0xcc, 0x80, 0x6e, 0x82, 0x8a,
    0x84, 0x87, 0x7f, 0x1e, 0xb8, 0xe5, 0xd9, 0x74, 0xd8, 0x73, 0xe0, 0x65, 0x22, 0x49, 0x01, 0x55,
    0x5f, 0xb8, 0x82, 0x15, 0x90, 0xa3, 0x3b, 0xac, 0xc6, 0x1e, 0x39, 0x70, 0x1c, 0xf9, 0xb4, 0x6b,
    0xd2, 0x5b, 0xf5, 0xf0, 0x59, 0x5b, 0xbe, 0x24, 0x65, 0x51, 0x41, 0x43, 0x8e, 0x7a, 0x10, 0x0b,
};
/* SHA-512("abc"), FIPS 180-4: los 8 primeros y los 8 últimos octetos */
static const u8 abc_ini[8] = { 0xdd, 0xaf, 0x35, 0xa1, 0x93, 0x61, 0x7a, 0xba };
static const u8 abc_fin[8] = { 0x2a, 0x9a, 0xc9, 0x4f, 0xa5, 0x4c, 0xa4, 0x9f };

int firma_autoprueba(void (*entre)(void))
{
    u8 f[64], h[64];
    static const u8 abc[3] = { 'a', 'b', 'c' };
    FirmaTrozo vacio = { abc, 0 };
    Sha512 s;
    int i;
    sha512_inicia(&s);
    sha512_mas(&s, abc, 3);
    sha512_fin(&s, h);
    if (!mismos(h, abc_ini, 8) || !mismos(h + 56, abc_fin, 8)) return 0;
    if (ed25519_comprueba(rfc1_firma, rfc1_publica, &vacio, 1) != 1) return 0;
    /* y con UN BIT cambiado tiene que FALLAR. El bit es de S (sigue siendo
       menor que L): la cuenta se hace entera, con otro [S]B, y no cuadra.
       (Son dos comprobaciones completas: en la placa, sin caché de datos,
       unos segundos; los demás cambios —R, la clave, el mensaje— se prueban
       en el anfitrión, pruebas_firma.c.) */
    if (entre) entre();     /* A-3: en la placa, el refresco del vigilante */
    for (i = 0; i < 64; i++) f[i] = rfc1_firma[i];
    f[40] ^= 0x01;
    if (ed25519_comprueba(f, rfc1_publica, &vacio, 1) != 0) return 0;
    return 1;
}
