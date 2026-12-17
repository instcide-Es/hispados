/* anfitrion/mem.c - (MEMORIA ALTA, 0.8.31; MEM-2 de Claude 1)
 * GlobalMemoryStatus (kernel32.c) en Linux, con ASan y UBSan: con 32 MB, 1 GB,
 * 2 GB, 3 GB y casi 4 GB de marcos (la llamada 15, de mentira), la física, la
 * libre y el archivo de paginación no pasan de 0x7FFFFFFF (positivos con
 * signo), física + pag no da la vuelta, y la carga
 * sale bien; con 32 MB, lo de siempre (total * 4096).
 * kernel32.c va aparte: prueba.sh lo compila y lo enlaza con este.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
typedef unsigned int u32;
typedef struct { u32 tam, carga, fisica, fisica_libre, pag, pag_libre, virt, virt_libre; } MEMORYSTATUS;
void __attribute__((stdcall)) GlobalMemoryStatus(MEMORYSTATUS *m);
int printf(const char *, ...);
void *malloc(unsigned long);
void free(void *);
void *m_pedir(u32 n) { return malloc(n ? n : 1); }
void m_soltar(void *p) { free(p); }
void pon_error(u32 e) { (void)e; }
void traza(const char *f, ...) { (void)f; }

static u32 m_libres, m_total;
u32 sys_dato(u32 cual) { return cual == 0 ? m_libres : cual == 1 ? m_total : 0; }

static int mal;
static void mira(const char *que, u32 total, u32 libres)
{
	MEMORYSTATUS m;
	int bien;
	m_total = total; m_libres = libres;
	GlobalMemoryStatus(&m);
	bien = m.tam == sizeof m && (int)m.fisica > 0 && (int)m.fisica_libre >= 0 && (int)m.pag > 0 && (int)m.pag_libre >= 0
	       && m.fisica_libre <= m.fisica && (unsigned long long)m.fisica + m.pag <= 0xFFFFFFFFull && m.carga <= 100
	       && m.fisica <= 0x7FFFFFFFu && m.pag <= 0x7FFFFFFFu;
	if (total <= 0x7FFFF)
		bien = bien && m.fisica == total * 4096 && m.fisica_libre == (libres > total ? total : libres) * 4096;
	else
		bien = bien && m.fisica == 0x7FFFFFFFu;
	if (libres > total)
		libres = total;
	bien = bien && m.carga == (total ? 100 - (u32)((unsigned long long)libres * 100 / total) : 0);
	printf("%s mem: %s: física %08X, libre %08X, pag %08X, carga %u %%\n", bien ? "BIEN" : "MAL", que, m.fisica, m.fisica_libre, m.pag, m.carga);
	if (!bien)
		mal++;
}

int main(void)
{
	mira("32 MB", 8160, 7800);
	mira("1 GB", 262112, 250000);
	mira("2 GB", 524256, 500000);
	mira("3 GB", 786400, 784160);
	mira("3 GB con 1 GB libre", 786400, 262144);
	mira("casi 4 GB", 0xFFFFF, 0xFFFF0);
	mira("libres de más (no pasa)", 1000, 2000);
	return mal != 0;
}
