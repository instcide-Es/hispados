/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/seguridad/ssh/sftpd.c - Hispa-64: SFTPD, el servidor de
 * SFTP (el subsistema «sftp» de SSHD; docs/64/PANEL.md, FTP/SFTP), escrito
 * desde la norma: el protocolo 3 de draft-ietf-secsh-filexfer-02 (el que
 * hablan el sftp de OpenSSH, FileZilla, WinSCP...).
 *
 *   SFTPD            por su entrada y su salida (lo arranca SSHD, ya como el
 *                    usuario que ha entrado, en su casa)
 *
 * El usuario, solo dentro de lo suyo: su casa ($HOME). [H-4] Las rutas
 * enteras son las de verdad, las que ve la cuenta en ORDENES
 * («/casa/CUENTA/Documentos/x»), y REALPATH dice la de verdad (la de «.»
 * es «/casa/CUENTA»); una entera que no empiece por la casa se toma, como
 * antes, desde la casa («/x» es «/casa/CUENTA/x»): nunca se sale de ella.
 * Las rutas se normalizan a mano (un «..» no pasa de la casa), sin enlaces (O_NOFOLLOW,
 * lstat, sin SYMLINK ni READLINK), y lo demás lo pone el núcleo (los permisos
 * del usuario: SFTPD corre como él, así que una carrera con un enlace no le da
 * nada que no pudiera ya). Solo se abren archivos de verdad (O_NONBLOCK y
 * S_ISREG: una tubería con nombre no lo cuelga). (DeepSeek, 07/12/2026.) Paquetes de 256 KB como mucho; READ, 64 KB cada vez; 64
 * manejadores abiertos. */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/time.h>

enum {
	FXP_INIT = 1, FXP_VERSION, FXP_OPEN, FXP_CLOSE, FXP_READ, FXP_WRITE, FXP_LSTAT, FXP_FSTAT, FXP_SETSTAT, FXP_FSETSTAT,
	FXP_OPENDIR, FXP_READDIR, FXP_REMOVE, FXP_MKDIR, FXP_RMDIR, FXP_REALPATH, FXP_STAT, FXP_RENAME, FXP_READLINK, FXP_SYMLINK,
	FXP_STATUS = 101, FXP_HANDLE, FXP_DATA, FXP_NAME, FXP_ATTRS, FXP_EXTENDED = 200,
};
enum { FX_OK, FX_EOF, FX_NO_SUCH_FILE, FX_PERMISSION_DENIED, FX_FAILURE, FX_BAD_MESSAGE, FX_NO_CONNECTION, FX_CONNECTION_LOST, FX_OP_UNSUPPORTED };
#define A_SIZE 1
#define A_UIDGID 2
#define A_PERM 4
#define A_ACMOD 8
#define A_EXT 0x80000000u
#define F_READ 1
#define F_WRITE 2
#define F_APPEND 4
#define F_CREAT 8
#define F_TRUNC 0x10
#define F_EXCL 0x20

#define MAX_PAQ (256u * 1024)
#define MAX_MAN 64

static char raiz[4096];		/* la casa del usuario */
static struct man {
	int uso, fd;
	DIR *d;
	char ruta[8192];
} M[MAX_MAN];

/* ---- leer y escribir ---- */
static int lee(void *d, size_t n)
{
	char *p = d;
	while (n) {
		ssize_t k = read(0, p, n);
		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0)
			return -1;
		p += k;
		n -= k;
	}
	return 0;
}

static int escribe(const void *d, size_t n)
{
	const char *p = d;
	while (n) {
		ssize_t k = write(1, p, n);
		if (k < 0 && errno == EINTR)
			continue;
		if (k <= 0)
			return -1;
		p += k;
		n -= k;
	}
	return 0;
}

typedef struct {
	const uint8_t *p;
	uint32_t n, i;
	int mal;
} rd;

static uint32_t r32(rd *r)
{
	uint32_t v;
	if (r->n - r->i < 4) {
		r->mal = 1;
		return 0;
	}
	v = (uint32_t)r->p[r->i] << 24 | (uint32_t)r->p[r->i + 1] << 16 | (uint32_t)r->p[r->i + 2] << 8 | r->p[r->i + 3];
	r->i += 4;
	return v;
}

static uint64_t r64(rd *r)
{
	uint64_t a = r32(r);
	return a << 32 | r32(r);
}

static const uint8_t *rcad(rd *r, uint32_t *n)
{
	uint32_t l = r32(r);
	const uint8_t *p;
	if (r->mal || l > r->n - r->i) {
		r->mal = 1;
		*n = 0;
		return (const uint8_t *)"";
	}
	p = r->p + r->i;
	r->i += l;
	*n = l;
	return p;
}

/* una cadena como texto (sin NUL dentro) */
static int rtexto(rd *r, char *d, size_t cabe)
{
	uint32_t n;
	const uint8_t *p = rcad(r, &n);
	if (r->mal || n >= cabe || memchr(p, 0, n))
		return -1;
	memcpy(d, p, n);
	d[n] = 0;
	return 0;
}

static uint8_t *sb;
static uint32_t sn, scabe;

static void w8(uint8_t v)
{
	if (sn + 1 > scabe) {
		scabe = scabe ? scabe * 2 : 65536;
		sb = realloc(sb, scabe);
		if (!sb)
			exit(1);
	}
	sb[sn++] = v;
}
static void w32(uint32_t v)
{
	w8(v >> 24);
	w8(v >> 16);
	w8(v >> 8);
	w8(v);
}
static void w64(uint64_t v)
{
	w32((uint32_t)(v >> 32));
	w32((uint32_t)v);
}
static void wcad(const void *d, uint32_t n)
{
	const uint8_t *p = d;
	uint32_t i;
	w32(n);
	for (i = 0; i < n; i++)
		w8(p[i]);
}
static void wtexto(const char *s)
{
	wcad(s, (uint32_t)strlen(s));
}

static void empieza(uint8_t tipo, uint32_t id)
{
	sn = 0;
	w32(0);
	w8(tipo);
	if (tipo != FXP_VERSION)
		w32(id);
}

static int manda(void)
{
	sb[0] = (uint8_t)((sn - 4) >> 24);
	sb[1] = (uint8_t)((sn - 4) >> 16);
	sb[2] = (uint8_t)((sn - 4) >> 8);
	sb[3] = (uint8_t)(sn - 4);
	return escribe(sb, sn);
}

static int estado(uint32_t id, uint32_t c, const char *msg)
{
	empieza(FXP_STATUS, id);
	w32(c);
	wtexto(msg);
	wtexto("es");
	return manda();
}

static uint32_t de_errno(int e)
{
	switch (e) {
	case ENOENT:
	case ENOTDIR:
		return FX_NO_SUCH_FILE;
	case EACCES:
	case EPERM:
	case EROFS:
		return FX_PERMISSION_DENIED;
	default:
		return FX_FAILURE;
	}
}

static int estado_errno(uint32_t id)
{
	int e = errno;
	char m[600];

	/* [H-4] lo que no está, con lo que se ve: en SFTP, solo la casa (lo
	 * enseñan los clientes que muestran el texto del servidor: FileZilla,
	 * WinSCP...; el sftp y el scp de OpenSSH dicen el suyo por el código) */
	if (de_errno(e) == FX_NO_SUCH_FILE || de_errno(e) == FX_PERMISSION_DENIED) {
		/* (una casa muy larga se corta en el texto: es solo para leerlo;
		 * mirar lo que devuelve snprintf quita el aviso de gcc) */
		if (snprintf(m, sizeof m, "%s (en SFTP solo se ve su casa: %s)", strerror(e), raiz[0] ? raiz : "/") >= (int)sizeof m)
			m[sizeof m - 1] = 0;
		return estado(id, de_errno(e), m);
	}
	return estado(id, de_errno(e), strerror(e));
}

/* ---- las rutas: la del cliente («/» es la casa) a la de verdad ----
 * v: la normalizada que ve el cliente («/a/b»); d: la de verdad */
static int ruta(const char *c, char *v, size_t cv, char *d, size_t cd)
{
	char t[2048];
	size_t k = 0, i = 0;
	if (strlen(c) >= sizeof t - 2)
		return -1;
	/* (relativas: desde «/»; la casa es el «directorio de trabajo») */
	v[0] = 0;
	while (c[i]) {
		size_t j;
		while (c[i] == '/')
			i++;
		j = i;
		while (c[j] && c[j] != '/')
			j++;
		if (j == i)
			break;
		if (j - i == 1 && c[i] == '.') {
		} else if (j - i == 2 && c[i] == '.' && c[i + 1] == '.') {
			while (k > 0 && t[k - 1] != '/')
				k--;
			if (k > 0)
				k--;	/* (la «/»: un «..» no pasa de «/») */
		} else {
			size_t x;
			for (x = i; x < j; x++)
				if ((unsigned char)c[x] < 0x20 || c[x] == '\\')
					return -1;
			if (k + 1 + (j - i) >= sizeof t)
				return -1;
			t[k++] = '/';
			memcpy(t + k, c + i, j - i);
			k += j - i;
		}
		i = j;
	}
	t[k] = 0;
	/* [H-4] la ruta de verdad de la casa delante («/casa/CUENTA/...», la de
	 * ORDENES y la que da REALPATH): se quita (sin mirar mayúsculas, como el
	 * FAT). Ya normalizada: un «..» no la deja fuera (lo que no empieza por
	 * la casa se toma desde la casa) */
	{
		size_t lr = strlen(raiz);

		if (lr && k >= lr && !strncasecmp(t, raiz, lr) && (t[lr] == 0 || t[lr] == '/')) {
			memmove(t, t + lr, k - lr + 1);
			k -= lr;
		}
	}
	if (snprintf(v, cv, "%s", k ? t : "/") >= (int)cv)
		return -1;
	if (snprintf(d, cd, "%s%s", raiz, t) >= (int)cd)
		return -1;
	return 0;
}

/* ningún componente de la ruta (desde la casa) es un enlace */
static int sin_enlaces(const char *d)
{
	char t[2048];
	size_t k = strlen(raiz), n = strlen(d);
	struct stat st;
	if (n >= sizeof t)
		return -1;
	memcpy(t, d, n + 1);
	while (k < n) {
		size_t j = k + 1;
		while (j < n && t[j] != '/')
			j++;
		t[j] = 0;
		if (lstat(t, &st) == 0 && S_ISLNK(st.st_mode)) {
			errno = EACCES;
			return -1;
		}
		if (j < n)
			t[j] = '/';
		k = j;
	}
	return 0;
}

static void atributos(const struct stat *st)
{
	w32(A_SIZE | A_UIDGID | A_PERM | A_ACMOD);
	w64((uint64_t)st->st_size);
	w32(st->st_uid);
	w32(st->st_gid);
	w32(st->st_mode);
	w32((uint32_t)st->st_atime);
	w32((uint32_t)st->st_mtime);
}

/* los atributos que manda el cliente (se leen; se usan los permisos y las horas) */
static int lee_atrib(rd *r, int *perm, uint32_t *at, uint32_t *mt, int *hay_t)
{
	uint32_t f = r32(r);
	*perm = -1;
	*hay_t = 0;
	if (f & A_SIZE)
		r64(r);
	if (f & A_UIDGID) {
		r32(r);
		r32(r);
	}
	if (f & A_PERM)
		*perm = (int)(r32(r) & 07777);
	if (f & A_ACMOD) {
		*at = r32(r);
		*mt = r32(r);
		*hay_t = 1;
	}
	if (f & A_EXT) {
		uint32_t n = r32(r), i, x;
		for (i = 0; i < n && !r->mal; i++) {
			rcad(r, &x);
			rcad(r, &x);
		}
	}
	return r->mal ? -1 : 0;
}

static void larga(char *d, size_t cabe, const char *nom, const struct stat *st)
{
	char m[11] = "----------", f[32];
	struct tm tm;
	time_t t = st->st_mtime;
	int i;
	if (S_ISDIR(st->st_mode))
		m[0] = 'd';
	else if (S_ISLNK(st->st_mode))
		m[0] = 'l';
	for (i = 0; i < 9; i++)
		if (st->st_mode & (0400 >> i))
			m[1 + i] = "rwxrwxrwx"[i];
	localtime_r(&t, &tm);
	strftime(f, sizeof f, "%b %e %H:%M", &tm);
	snprintf(d, cabe, "%s    1 %-8u %-8u %8llu %s %s", m, (unsigned)st->st_uid, (unsigned)st->st_gid, (unsigned long long)st->st_size, f, nom);
}

static int man_nuevo(void)
{
	int i;
	for (i = 0; i < MAX_MAN; i++)
		if (!M[i].uso) {
			memset(&M[i], 0, sizeof M[i]);
			M[i].uso = 1;
			M[i].fd = -1;
			return i;
		}
	return -1;
}

static int man_de(rd *r)
{
	uint32_t n;
	const uint8_t *p = rcad(r, &n);
	uint32_t h;
	if (r->mal || n != 4)
		return -1;
	h = (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
	return h < MAX_MAN && M[h].uso ? (int)h : -1;
}

static int da_man(uint32_t id, int h)
{
	uint8_t b[4] = { 0, 0, 0, (uint8_t)h };
	empieza(FXP_HANDLE, id);
	wcad(b, 4);
	return manda();
}

static int atiende(const uint8_t *p, uint32_t n)
{
	rd r = { p + 1, n - 1, 0, 0 };
	uint8_t tipo = p[0];
	uint32_t id;
	char c[2048], v[2048], d[8192], c2[2048], v2[2048], d2[8192];
	struct stat st;
	if (tipo == FXP_INIT) {
		empieza(FXP_VERSION, 0);
		w32(3);
		return manda();
	}
	id = r32(&r);
	if (r.mal)
		return -1;
	switch (tipo) {
	case FXP_REALPATH:
		if (rtexto(&r, c, sizeof c) < 0 || ruta(c, v, sizeof v, d, sizeof d) < 0)
			return estado(id, FX_BAD_MESSAGE, "ruta mala");
		/* [H-4] la de verdad (la casa delante): la misma que en ORDENES */
		empieza(FXP_NAME, id);
		w32(1);
		wtexto(d[0] ? d : "/");
		wtexto(d[0] ? d : "/");
		w32(0);
		return manda();
	case FXP_STAT:
	case FXP_LSTAT:
		if (rtexto(&r, c, sizeof c) < 0 || ruta(c, v, sizeof v, d, sizeof d) < 0)
			return estado(id, FX_BAD_MESSAGE, "ruta mala");
		if (sin_enlaces(d) < 0 || lstat(d, &st) < 0)
			return estado_errno(id);
		empieza(FXP_ATTRS, id);
		atributos(&st);
		return manda();
	case FXP_FSTAT: {
		int h = man_de(&r);
		if (h < 0 || M[h].fd < 0 || fstat(M[h].fd, &st) < 0)
			return estado(id, FX_FAILURE, "manejador malo");
		empieza(FXP_ATTRS, id);
		atributos(&st);
		return manda();
	}
	case FXP_OPEN: {
		uint32_t pf;
		int fl = O_CLOEXEC | O_NOFOLLOW, perm, ht, h;
		uint32_t at, mt;
		if (rtexto(&r, c, sizeof c) < 0 || ruta(c, v, sizeof v, d, sizeof d) < 0)
			return estado(id, FX_BAD_MESSAGE, "ruta mala");
		pf = r32(&r);
		if (lee_atrib(&r, &perm, &at, &mt, &ht) < 0)
			return estado(id, FX_BAD_MESSAGE, "atributos malos");
		if ((pf & F_READ) && (pf & F_WRITE))
			fl |= O_RDWR;
		else if (pf & F_WRITE)
			fl |= O_WRONLY;
		else
			fl |= O_RDONLY;
		if (pf & F_APPEND)
			fl |= O_APPEND;
		if (pf & F_CREAT)
			fl |= O_CREAT;
		if (pf & F_TRUNC)
			fl |= O_TRUNC;
		if (pf & F_EXCL)
			fl |= O_EXCL;
		if (!strcmp(v, "/") || sin_enlaces(d) < 0)
			return estado(id, FX_PERMISSION_DENIED, "no");
		h = man_nuevo();
		if (h < 0)
			return estado(id, FX_FAILURE, "demasiados abiertos");
		/* (sin esperar: una tubería con nombre no cuelga al servidor; y solo archivos de verdad) */
		M[h].fd = open(d, fl | O_NONBLOCK, perm >= 0 ? perm & 0777 : 0644);
		if (M[h].fd < 0) {
			M[h].uso = 0;
			return estado_errno(id);
		}
		if (fstat(M[h].fd, &st) < 0 || !S_ISREG(st.st_mode)) {
			close(M[h].fd);
			M[h].uso = 0;
			return estado(id, FX_FAILURE, "no es un archivo");
		}
		fcntl(M[h].fd, F_SETFL, fcntl(M[h].fd, F_GETFL) & ~O_NONBLOCK);
		return da_man(id, h);
	}
	case FXP_CLOSE: {
		int h = man_de(&r), e = 0;
		if (h < 0)
			return estado(id, FX_FAILURE, "manejador malo");
		if (M[h].fd >= 0)
			e = close(M[h].fd);
		if (M[h].d)
			closedir(M[h].d);
		M[h].uso = 0;
		return e ? estado_errno(id) : estado(id, FX_OK, "bien");
	}
	case FXP_READ: {
		int h = man_de(&r);
		uint64_t of = r64(&r);
		uint32_t l = r32(&r);
		static uint8_t b[65536];
		ssize_t k;
		if (h < 0 || M[h].fd < 0 || r.mal)
			return estado(id, FX_FAILURE, "manejador malo");
		if (l > sizeof b)
			l = sizeof b;
		k = pread(M[h].fd, b, l, (off_t)of);
		if (k < 0)
			return estado_errno(id);
		if (k == 0)
			return estado(id, FX_EOF, "fin");
		empieza(FXP_DATA, id);
		wcad(b, (uint32_t)k);
		return manda();
	}
	case FXP_WRITE: {
		int h = man_de(&r);
		uint64_t of = r64(&r);
		uint32_t l;
		const uint8_t *dd = rcad(&r, &l);
		size_t hecho = 0;
		if (h < 0 || M[h].fd < 0 || r.mal)
			return estado(id, FX_FAILURE, "manejador malo");
		while (hecho < l) {
			ssize_t k = pwrite(M[h].fd, dd + hecho, l - hecho, (off_t)(of + hecho));
			if (k < 0 && errno == EINTR)
				continue;
			if (k <= 0)
				return estado_errno(id);
			hecho += k;
		}
		return estado(id, FX_OK, "bien");
	}
	case FXP_SETSTAT:
	case FXP_FSETSTAT: {
		int perm, ht, h = -1;
		uint32_t at = 0, mt = 0;
		if (tipo == FXP_SETSTAT) {
			if (rtexto(&r, c, sizeof c) < 0 || ruta(c, v, sizeof v, d, sizeof d) < 0)
				return estado(id, FX_BAD_MESSAGE, "ruta mala");
		} else if ((h = man_de(&r)) < 0)
			return estado(id, FX_FAILURE, "manejador malo");
		if (lee_atrib(&r, &perm, &at, &mt, &ht) < 0)
			return estado(id, FX_BAD_MESSAGE, "atributos malos");
		/* los permisos y las horas, si se puede; lo demás, sin error (como hace la casa FAT) */
		if (h >= 0 && M[h].fd >= 0) {
			if (perm >= 0)
				(void)!fchmod(M[h].fd, (mode_t)perm);
			if (ht) {
				struct timeval tv[2] = { { at, 0 }, { mt, 0 } };
				(void)!futimes(M[h].fd, tv);
			}
		} else if (h < 0) {
			if (sin_enlaces(d) < 0)
				return estado_errno(id);
			if (perm >= 0)
				(void)!chmod(d, (mode_t)perm);
			if (ht) {
				struct timeval tv[2] = { { at, 0 }, { mt, 0 } };
				(void)!utimes(d, tv);
			}
		}
		return estado(id, FX_OK, "bien");
	}
	case FXP_OPENDIR: {
		int h;
		if (rtexto(&r, c, sizeof c) < 0 || ruta(c, v, sizeof v, d, sizeof d) < 0)
			return estado(id, FX_BAD_MESSAGE, "ruta mala");
		if (sin_enlaces(d) < 0)
			return estado_errno(id);
		h = man_nuevo();
		if (h < 0)
			return estado(id, FX_FAILURE, "demasiados abiertos");
		M[h].d = opendir(d);
		if (!M[h].d) {
			M[h].uso = 0;
			return estado_errno(id);
		}
		snprintf(M[h].ruta, sizeof M[h].ruta, "%s", d);
		return da_man(id, h);
	}
	case FXP_READDIR: {
		int h = man_de(&r), k = 0;
		struct dirent *e = 0;
		uint32_t pos;
		if (h < 0 || !M[h].d)
			return estado(id, FX_FAILURE, "manejador malo");
		empieza(FXP_NAME, id);
		pos = sn;
		w32(0);
		int vistos = 0;
		while (k < 64 && vistos++ < 256 && (e = readdir(M[h].d))) {
			char l[600];
			/* (desde la carpeta abierta: sin volver a mirar la ruta) */
			if (fstatat(dirfd(M[h].d), e->d_name, &st, AT_SYMLINK_NOFOLLOW) < 0)
				continue;
			wtexto(e->d_name);
			larga(l, sizeof l, e->d_name, &st);
			wtexto(l);
			atributos(&st);
			k++;
		}
		if (!k && !e)
			return estado(id, FX_EOF, "fin");
		sb[pos] = (uint8_t)(k >> 24);
		sb[pos + 1] = (uint8_t)(k >> 16);
		sb[pos + 2] = (uint8_t)(k >> 8);
		sb[pos + 3] = (uint8_t)k;
		return manda();
	}
	case FXP_REMOVE:
		if (rtexto(&r, c, sizeof c) < 0 || ruta(c, v, sizeof v, d, sizeof d) < 0)
			return estado(id, FX_BAD_MESSAGE, "ruta mala");
		if (sin_enlaces(d) < 0 || lstat(d, &st) < 0)
			return estado_errno(id);
		if (S_ISDIR(st.st_mode))
			return estado(id, FX_FAILURE, "es una carpeta (rmdir)");
		return unlink(d) < 0 ? estado_errno(id) : estado(id, FX_OK, "bien");
	case FXP_MKDIR: {
		int perm, ht;
		uint32_t at, mt;
		if (rtexto(&r, c, sizeof c) < 0 || ruta(c, v, sizeof v, d, sizeof d) < 0 || lee_atrib(&r, &perm, &at, &mt, &ht) < 0)
			return estado(id, FX_BAD_MESSAGE, "ruta mala");
		if (sin_enlaces(d) < 0)
			return estado_errno(id);
		return mkdir(d, perm >= 0 ? (mode_t)(perm & 0777) : 0755) < 0 ? estado_errno(id) : estado(id, FX_OK, "bien");
	}
	case FXP_RMDIR:
		if (rtexto(&r, c, sizeof c) < 0 || ruta(c, v, sizeof v, d, sizeof d) < 0)
			return estado(id, FX_BAD_MESSAGE, "ruta mala");
		if (!strcmp(v, "/"))
			return estado(id, FX_PERMISSION_DENIED, "no");
		if (sin_enlaces(d) < 0)
			return estado_errno(id);
		return rmdir(d) < 0 ? estado_errno(id) : estado(id, FX_OK, "bien");
	case FXP_RENAME:
		if (rtexto(&r, c, sizeof c) < 0 || ruta(c, v, sizeof v, d, sizeof d) < 0 || rtexto(&r, c2, sizeof c2) < 0 || ruta(c2, v2, sizeof v2, d2, sizeof d2) < 0)
			return estado(id, FX_BAD_MESSAGE, "ruta mala");
		if (!strcmp(v, "/") || !strcmp(v2, "/") || sin_enlaces(d) < 0 || sin_enlaces(d2) < 0)
			return estado(id, FX_PERMISSION_DENIED, "no");
		/* (la norma: no sobre uno que ya está) */
		if (lstat(d2, &st) == 0)
			return estado(id, FX_FAILURE, "ya hay uno que se llama así");
		return rename(d, d2) < 0 ? estado_errno(id) : estado(id, FX_OK, "bien");
	case FXP_READLINK:
	case FXP_SYMLINK:
		return estado(id, FX_OP_UNSUPPORTED, "sin enlaces en Hispa-64");
	default:
		return estado(id, FX_OP_UNSUPPORTED, "no se sabe hacer");
	}
}

int main(void)
{
	const char *h = getenv("HOME");
	uint8_t c[4], *p = malloc(MAX_PAQ);
	struct stat st;
	if (!p)
		return 1;
	/* (sin realpath, la casa tal cual: ya es una ruta entera, la da SSHD) */
	if (h && h[0] == '/' && !realpath(h, raiz))
		snprintf(raiz, sizeof raiz, "%s", h);
	if (!h || h[0] != '/' || strstr(raiz, "/..") || stat(raiz, &st) < 0 || !S_ISDIR(st.st_mode)) {
		fprintf(stderr, "SFTPD: sin casa ($HOME)\n");
		return 1;
	}
	if (!strcmp(raiz, "/"))
		raiz[0] = 0;
	umask(022);
	for (;;) {
		uint32_t n;
		if (lee(c, 4) < 0)
			return 0;
		n = (uint32_t)c[0] << 24 | (uint32_t)c[1] << 16 | (uint32_t)c[2] << 8 | c[3];
		if (n < 1 || n > MAX_PAQ || lee(p, n) < 0)
			return 1;
		if (atiende(p, n) < 0)
			return 1;
	}
}
