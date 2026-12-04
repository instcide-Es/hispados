/* cbc_check_length (BearSSL 7bea48e): un registro de 33 octetos con AES-CBC
 * y HMAC-SHA256 (bloque 16, MAC 32) no es múltiplo del bloque: no vale */
#include <stdio.h>
#include "bearssl.h"
int main(void)
{
	br_sslrec_in_cbc_context cc;
	unsigned char k[16] = { 0 }, mk[32] = { 0 }, iv[16] = { 0 };
	const br_sslrec_in_cbc_class *v = &br_sslrec_in_cbc_vtable;
	int a, b;
	v->init(&cc.vtable, &br_aes_ct64_cbcdec_vtable, k, 16, &br_sha256_vtable, mk, 32, 32, iv);
	a = cc.vtable->inner.check_length((const br_sslrec_in_class **)&cc.vtable, 64 + 1);
	b = cc.vtable->inner.check_length((const br_sslrec_in_class **)&cc.vtable, 64);
	printf("65: %s; 64: %s\n", a ? "vale" : "no vale", b ? "vale" : "no vale");
	return !(a == 0 && b != 0);
}
