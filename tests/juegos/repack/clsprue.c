/* CLS-PRUE.DLL - (REPACK) un códec CLS de mentira, como el CLS-MSC.DLL del
 * instalador de Carlos: importa de KERNEL32 RtlMoveMemory y RtlFillMemory
 * (como los de Delphi: MoveMemory y FillMemory de Windows.pas) y las usa en
 * su DllMain, que corre dentro de la de unarc.dll; exporta ClsMain.
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
typedef unsigned int u32;
#define WINAPI __attribute__((stdcall))
void WINAPI RtlMoveMemory(void *, const void *, u32);
void WINAPI RtlFillMemory(void *, u32, unsigned char);
static char buf[16];
static int listo;
int ClsMain(int op, void *cb, void *inst) { (void)cb; (void)inst; return op == 0 && listo ? 1 : -1; }
int WINAPI DllMain(void *h, u32 r, void *x)
{
	(void)h; (void)x;
	if (r == 1) {
		RtlFillMemory(buf, 8, 'h');
		RtlMoveMemory(buf + 8, buf, 8);
		listo = buf[15] == 'h';
	}
	return 1;
}
