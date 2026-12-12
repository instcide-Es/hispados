/* DMxxxx.DLL - (REPACK) DLL cuya DllMain hace lo que el cargador de Windows
 * aguanta (lo llama guardando registros y pila, y con su propio manejador de
 * SEH), para la prueba REPACK /DLLMAIN. Cada una, con -DVARIANTE:
 *   DMCDECL: DllMain «cdecl» (vuelve con «ret», sin quitar sus 3 argumentos)
 *            y estropeando EBX, ESI y EDI;
 *   DMRET:   solo «mov eax, 1 / ret» (cdecl, sin tocar nada más: como la
 *            entrada mínima de una DLL hecha a mano; el CLS-MSC.DLL de Carlos
 *            dejaba ECX y EDX como estaban y EAX = 1);
 *   DMCOGE:  dentro de su DllMain, una función de WIN32.BIN falla (un
 *            puntero malo a CharUpperBuffA) y ella misma recoge la excepción
 *            con su marco de SEH y sigue (luego vuelve bien: TRUE);
 *   DMFALLA: a su DllMain se le escapa una excepción (escribe en 0);
 *   DMNO:    su DllMain dice FALSE.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include "../j.h"
#define TRUE 1
int Hola(void) { return 42; }
#if defined(DMCDECL)
__asm__(".text\n.globl DllMain\nDllMain:\n"
	"  movl $0x11111111, %ebx\n  movl $0x22222222, %esi\n  movl $0x33333333, %edi\n"
	"  movl $1, %eax\n  ret\n");
#elif defined(DMRET)
__asm__(".text\n.globl DllMain\nDllMain:\n  movl $1, %eax\n  ret\n");
int ClsMain(int op, void *cb, void *inst) { (void)cb; (void)inst; return op == 0 ? 1 : -1; }
#elif defined(DMCOGE)
u32 WINAPI CharUpperBuffA(char *, u32);
typedef struct MARCO { struct MARCO *sig; void *manejador; } MARCO;
u32 esp_salvo, cogida;
extern char dm_sigue[];
int maneja(EXCEPTION_RECORD *r, MARCO *m, CONTEXT *c, void *dc)
{
	(void)m; (void)dc;
	if (r->ExceptionFlags & 6)
		return 1;
	cogida = r->ExceptionCode;
	c->Eip = (u32)dm_sigue;
	c->Esp = esp_salvo;
	return 0;
}
void __attribute__((noinline)) mala(void) { CharUpperBuffA((char *)0x10, 4); }
/* el marco, llamar a la que falla y seguir detrás (en asm: la pila, fija) */
void prueba(void);
__asm__(".text\nprueba:\n"
	"  pushl %ebp\n  pushl %ebx\n  pushl %esi\n  pushl %edi\n"
	"  pushl $maneja\n  pushl %fs:0\n  movl %esp, %fs:0\n"
	"  movl %esp, esp_salvo\n"
	"  call mala\n"
	".globl dm_sigue\ndm_sigue:\n"
	"  movl esp_salvo, %esp\n"
	"  popl %ecx\n  movl %ecx, %fs:0\n  addl $4, %esp\n"
	"  popl %edi\n  popl %esi\n  popl %ebx\n  popl %ebp\n  ret\n");
u32 Cogida(void) { return cogida; }
BOOL WINAPI DllMain(HANDLE h, u32 r, void *x)
{
	(void)h; (void)x;
	if (r == 1)
		prueba();
	return TRUE;
}
#elif defined(DMFALLA)
BOOL WINAPI DllMain(HANDLE h, u32 r, void *x)
{
	(void)h; (void)x;
	if (r == 1)
		*(volatile int *)0 = 7;
	return TRUE;
}
#else   /* DMNO */
BOOL WINAPI DllMain(HANDLE h, u32 r, void *x) { (void)h; (void)x; return r != 1; }
#endif
