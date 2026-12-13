/* anfitrion/ace.c - (AUDITORÍA 0.8.26, [8]) las ACL de ADVAPI32 (otros.c:
 * GetAce, GetAclInformation, AddAccessAllowedAce) en Linux, con ASan: una
 * ACL que dice tener más ACE de las que caben, o ACE que dicen medir de más
 * o 0; lo normal; y 20.000 ACL al azar. Se incluye otros.c.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../otros.c"

int printf(const char *, ...);
int fflush(void *);
void *malloc(unsigned long);
void free(void *);
int rand(void);
void srand(unsigned);
void *mmap(void *, unsigned long, int, int, int, long);
int mprotect(void *, unsigned long, int);
int munmap(void *, unsigned long);
static u32 error_puesto;
void pon_error(u32 e) { error_puesto = e; }
void traza(const char *f, ...) { (void)f; }

static int mal;
static void dice(int bien, const char *que)
{
	printf("%s %s\n", bien ? "BIEN" : "MAL", que);
	fflush(0);
	if (!bien)
		mal++;
}
/* «n» octetos al final de una página, con otra sin permiso detrás */
static u8 *pagina_final(u32 n)
{
	u8 *p = mmap(0, 8192, 3, 0x22, -1, 0);
	mprotect(p + 4096, 4096, 0);
	memset(p, 0, 4096);
	return p + 4096 - n;
}

int main(void)
{
	static const u8 sid[12] = { 1, 1, 0, 0, 0, 0, 0, 5, 18, 0, 0, 0 };
	u8 *a;
	void *ace = 0;
	u32 inf[3], k;
	/* lo normal: dos ACE */
	a = pagina_final(64);
	dice(InitializeAcl(a, 64, 2) && AddAccessAllowedAce(a, 2, 1, sid) && AddAccessDeniedAce(a, 2, 2, sid), "ace: lo normal: InitializeAcl y dos ACE");
	dice(GetAce(a, 1, &ace) && ace == a + 8 + 20 && ((u8 *)ace)[0] == 1, "ace: GetAce(1), la segunda");
	dice(GetAclInformation(a, inf, 12, 2) && inf[0] == 2 && inf[1] == 48 && inf[2] == 16, "ace: GetAclInformation: 2 ACE, 48 usados, 16 libres");
	/* 200 ACE en 16 octetos (antes: leía fuera de la ACL) */
	a = pagina_final(16);
	a[0] = 2; *(u16 *)(a + 2) = 16; *(u16 *)(a + 4) = 200;
	*(u16 *)(a + 8 + 2) = 8;
	dice(!GetAce(a, 150, &ace), "ace: GetAce(150) en una ACL de 16 octetos que dice tener 200: no");
	dice(!GetAclInformation(a, inf, 12, 2), "ace: GetAclInformation de esa: no");
	dice(!AddAccessAllowedAce(a, 2, 1, sid), "ace: AddAccessAllowedAce en esa: no");
	/* una ACE que dice medir 0 (antes: daba siempre la misma) y otra 0xFFFF */
	a = pagina_final(32);
	a[0] = 2; *(u16 *)(a + 2) = 32; *(u16 *)(a + 4) = 2;
	*(u16 *)(a + 8 + 2) = 0;
	dice(!GetAce(a, 1, &ace), "ace: una ACE de 0 octetos: no");
	*(u16 *)(a + 8 + 2) = 0xFFFF;
	dice(!GetAce(a, 1, &ace) && !GetAce(a, 0, &ace), "ace: una ACE de 0xFFFF octetos en 32: no (ni ella misma)");
	/* al azar */
	srand(828);
	for (k = 0; k < 20000; k++) {
		u32 n = 8 + rand() % 120, j;
		a = pagina_final(n);
		for (j = 0; j < n; j++)
			a[j] = rand() % 3 ? rand() % 24 : rand();
		a[0] = 2;
		*(u16 *)(a + 2) = (u16)(rand() % 2 ? n : rand() % (n + 1));
		if (*(u16 *)(a + 2) < 8 || *(u16 *)(a + 2) > n)
			*(u16 *)(a + 2) = (u16)n;
		GetAce(a, rand() % 8, &ace);
		GetAclInformation(a, inf, 12, 2);
		AddAccessAllowedAce(a, 2, 1, sid);
		munmap((void *)(((u32)a) & ~4095u), 8192);
	}
	dice(1, "ace: 20.000 ACL al azar sin leer ni escribir fuera");
	printf("ace: %d mal\n", mal);
	return mal != 0;
}
