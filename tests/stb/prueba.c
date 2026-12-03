/* Prueba de los arreglos de stb_image (GHSL-2023-145/147/149/150), con ASan.
 * Uso: prueba GIF|TGA|PIC archivo */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_HDR
#include "stb_image.h"

int main(int argc, char **argv)
{
	FILE *f;
	unsigned char *d, *img;
	long n;
	int w = 0, h = 0, z = 0, c = 0, *retrasos = NULL;

	if (argc < 3 || !(f = fopen(argv[2], "rb")))
		return 2;
	fseek(f, 0, SEEK_END);
	n = ftell(f);
	fseek(f, 0, SEEK_SET);
	d = malloc(n);
	if (fread(d, 1, n, f) != (size_t)n)
		return 2;
	fclose(f);
	if (!strcmp(argv[1], "GIF")) {
		img = stbi_load_gif_from_memory(d, (int)n, &retrasos, &w, &h, &z, &c, 4);
		/* como el Mirador: si falla, libera los retrasos */
		free(retrasos);
		printf("GIF: %s (%dx%d, %d cuadros)\n", img ? "leído" : "no se lee", w, h, z);
	} else {
		img = stbi_load_from_memory(d, (int)n, &w, &h, &c, 3);
		printf("%s: %s\n", argv[1], img ? "leído (con memoria sin escribir)" : "no se lee");
	}
	stbi_image_free(img);
	free(d);
	return 0;
}
