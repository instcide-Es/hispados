/* Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior.
 * nucleo64/programas/servidor/panel/ayu_cliente.c - el Panel Hispa: entrar con
 * CERTIFICADO DE CLIENTE (mTLS), la segunda cerradura por delante de la
 * contraseña y el 2FA (docs/64/PANEL.md §16).
 *
 * Una autoridad propia DEL EQUIPO, solo para los clientes del panel (no es la
 * del certificado del servidor ni ninguna de fuera):
 *   /casa/.hispa/panel/clientes/          de root, 0700 (/casa/.hispa: el núcleo
 *                                         no deja entrar a nadie más que uid 0)
 *     ca.key                              su clave (P-256), 0600
 *     ca.pem                              su certificado (10 años, CA:TRUE, pathlen:0)
 *     ca.cnf                              la de «OPENSSL ca» (la rehace esto)
 *     index.txt, emitidos/SERIE.pem       lo emitido (y lo revocado)
 *     crl.pem, crl-hasta.txt              la lista de revocados (30 días) y hasta cuándo
 *   /casa/.conf/nginx-panel/clientes-ca.pem, clientes.crl
 *                                         lo que lee el nginx del panel (de root, 644:
 *                                         no es secreto; nadie más lo escribe)
 * Lo hace la orden OPENSSL (paquete «acme», OpenSSL 3.5) como uid 0, con su
 * argv fijo y sin intérprete. Solo desde la consola (ADMIN PANEL cliente ...):
 * no hay ninguna acción de la web para emitir, revocar ni cambiar el modo. */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/file.h>
#include <sys/stat.h>
#include "ayudante.h"
#include "cuentas.h"
#include "monocypher.h"

#define CLI_DIAS_CA 3650
#define CLI_DIAS 365
#define CLI_DIAS_MAX 825
#define CLI_CRL_DIAS 30
#define CLI_CRL_MARGEN (15 * 86400)
#define CLI_IDX_MAX (3 << 20)	/* (MT-4) index.txt: lee_archivo lee 4 MB; «nuevo» se niega antes */

/* ---- dónde ---- */
static const char *cli_dir(void)
{
	static char r[400];
	if (!r[0])
		snprintf(r, sizeof r, "%s/clientes", p_dir_panel());
	return r;
}

static void en_dir(char *d, size_t cabe, const char *nombre)
{
	snprintf(d, cabe, "%s/%s", cli_dir(), nombre);
}

const char *cliente_ca_publica(void)
{
	static char r[400];
	if (!r[0])
		snprintf(r, sizeof r, "%s/nginx-panel/clientes-ca.pem", p_conf());
	return r;
}

const char *cliente_crl_publica(void)
{
	static char r[400];
	if (!r[0])
		snprintf(r, sizeof r, "%s/nginx-panel/clientes.crl", p_conf());
	return r;
}

static int hay_ca(void)
{
	char a[500], b[500];
	en_dir(a, sizeof a, "ca.key");
	en_dir(b, sizeof b, "ca.pem");
	return access(a, R_OK) == 0 && access(b, R_OK) == 0;
}

/* ---- desde dónde no hace falta, en «fuera» (lo mismo en nginx: geo) ----
 * (MT-3 y F-1, auditoría de Claude 1) nginx no sabe por qué interfaz llega
 * una conexión, solo la dirección; y 100.64.0.0/10 no es solo Tailscale: es
 * el rango de CGNAT de los operadores. Por eso «fuera» SOLO exime cuando el
 * puerto del panel está abierto solo al túnel, en los ajustes (PANEL desde
 * tunel) y en el cortafuegos del núcleo de verdad («:tunel», que mira la
 * interfaz): así, a una 100.64.x de un operador, o de alguien de la red de
 * casa que se la ponga, ni le llega el puerto. Si no (todos, local, cerrado o
 * sin poder leer el cortafuegos): no se exime a nadie (como «exigido»),
 * «modo fuera» se niega y, si cambia luego por otro camino (ADMIN SEGURIDAD),
 * cliente_tic rehace la configuración de nginx en 10 s y el ayudante lo mira
 * en cada petición. Ni 127.0.0.1 ni ::1 (desde el propio equipo llega también
 * PHP), ni la red de casa por dirección. */
static const char *const EXENTAS_TUNEL[] = { "100.64.0.0/10", "fd7a:115c:a1e0::/48", 0 };

int cliente_fuera_vale(void)
{
	char de[8] = "";
	/* (F-1, auditoría de Claude 1) solo «tunel»: con «local», el cortafuegos
	 * deja llegar a cualquiera de la red de casa, y uno de casa puede ponerse
	 * una 100.64.x; así que con «local» (o cerrado, o sin poder leerlo),
	 * certificado para todos */
	if (strcmp(panel_desde(), "tunel"))
		return 0;
	return cf_abierto_desde(panel_puerto_publico(), de, sizeof de) > 0 && !strcmp(de, "tunel");
}

static int en_red(const char *ip, const char *red)
{
	unsigned char a[16], b[16];
	char r[64], *barra;
	int bits, fam, n, i;
	copia(r, red, sizeof r);
	barra = strchr(r, '/');
	if (!barra)
		return 0;
	*barra = 0;
	bits = atoi(barra + 1);
	fam = strchr(r, ':') ? AF_INET6 : AF_INET;
	if ((fam == AF_INET6) != (strchr(ip, ':') != 0) || inet_pton(fam, r, b) != 1 || inet_pton(fam, ip, a) != 1)
		return 0;
	n = fam == AF_INET6 ? 16 : 4;
	for (i = 0; i < n && bits > 0; i++, bits -= 8) {
		unsigned m = bits >= 8 ? 0xff : (0xff << (8 - bits)) & 0xff;
		if ((a[i] & m) != (b[i] & m))
			return 0;
	}
	return 1;
}

int cliente_ip_exenta(const char *ip)
{
	int i;
	if (!cliente_fuera_vale())
		return 0;
	for (i = 0; EXENTAS_TUNEL[i]; i++)
		if (en_red(ip, EXENTAS_TUNEL[i]))
			return 1;
	return 0;
}

int cliente_hace_falta(const char *ip)
{
	if (!strcmp(panel_cliente(), "exigido"))
		return 1;
	if (!strcmp(panel_cliente(), "fuera"))
		return !cliente_ip_exenta(ip);
	return 0;
}

/* ---- la configuración del nginx del panel ---- */
void cliente_conf_http(jb *j)
{
	int i;
	jb_txt(j, "    # (mTLS, docs/64/PANEL.md §16) quién entra con certificado de cliente: «SERIE;CN=cuenta.aparato»,\n"
		  "    # solo con uno bueno de la autoridad de este equipo; si no, vacío (y entonces no se manda)\n"
		  "    map $ssl_client_verify $hispa_cliente {\n        SUCCESS \"$ssl_client_serial;$ssl_client_s_dn\";\n        default \"\";\n    }\n\n");
	if (strcmp(panel_cliente(), "fuera"))
		return;
	jb_txt(j, "    # «fuera»: sin certificado, solo desde el túnel, y solo con el puerto NO abierto a todos\n"
		  "    # (si no, nadie: como «exigido»)\n"
		  "    geo $hispa_sin_certificado_vale {\n        default 0;\n");
	if (cliente_fuera_vale())
		for (i = 0; EXENTAS_TUNEL[i]; i++)
			jb_fmt(j, "        %s 1;\n", EXENTAS_TUNEL[i]);
	jb_txt(j, "    }\n"
		  "    map \"$ssl_client_verify:$hispa_sin_certificado_vale\" $hispa_cliente_falta {\n"
		  "        \"~^SUCCESS:\" 0;\n        \"NONE:1\" 0;\n        default 1;\n    }\n\n");
}

void cliente_conf_server(jb *j)
{
	const char *m = panel_cliente();
	if (!strcmp(m, "apagado"))
		return;
	jb_fmt(j, "        # (mTLS, modo «%s») el certificado de cliente: solo los de la autoridad de este equipo\n"
		  "        # (la única en ssl_client_certificate; ni las del sistema ni la del certificado del servidor),\n"
		  "        # sin intermedias (ssl_verify_depth 1), con la lista de revocados (si falta o ha caducado,\n"
		  "        # no entra nadie: falla cerrado), solo TLS 1.3 (sin renegociar; el certificado del cliente,\n"
		  "        # cifrado) y sin reanudar sesiones de TLS (cada conexión nueva se mira con la lista de ahora)\n"
		  "        ssl_protocols TLSv1.3;\n"
		  "        ssl_client_certificate %s;\n        ssl_crl %s;\n"
		  "        ssl_verify_client %s;\n        ssl_verify_depth 1;\n"
		  "        ssl_session_cache off;\n        ssl_session_tickets off;\n"
		  "        # sin certificado (496) o con uno que no vale (495): se cierra sin contestar nada\n"
		  "        error_page 495 496 = @hispa_sin_certificado;\n"
		  "        location @hispa_sin_certificado {\n            return 444;\n        }\n",
		  m, cliente_ca_publica(), cliente_crl_publica(), !strcmp(m, "fuera") ? "optional" : "on");
	if (!strcmp(m, "fuera"))
		jb_txt(j, "        if ($hispa_cliente_falta) {\n            return 444;\n        }\n");
}

/* ---- lo emitido (index.txt de OPENSSL ca) ---- */
struct emitido {
	char estado;		/* V vale, R revocado, E caducado (según OpenSSL) */
	int64_t caduca, revocado;
	char serie[72];		/* sin ceros delante */
	char serie_idx[72];	/* como está en index.txt (y emitidos/SERIE.pem) */
	char cuenta[24], aparato[24];
};
static struct emitido *EM;	/* (MT-4) crece con lo emitido */
static int nem, cap_em;
static struct stat idx_visto;
static int idx_hay;

static int64_t fecha_asn1(const char *s)
{
	struct tm tm;
	int n = 0;
	size_t l = strcspn(s, "Z,\t");
	memset(&tm, 0, sizeof tm);
	if (l == 12)
		n = sscanf(s, "%2d%2d%2d%2d%2d%2d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec), tm.tm_year += tm.tm_year < 50 ? 100 : 0;
	else if (l == 14)
		n = sscanf(s, "%4d%2d%2d%2d%2d%2d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday, &tm.tm_hour, &tm.tm_min, &tm.tm_sec), tm.tm_year -= 1900;
	if (n != 6 || tm.tm_mon < 1 || tm.tm_mon > 12 || tm.tm_mday < 1 || tm.tm_mday > 31 || tm.tm_hour > 23 || tm.tm_min > 59 || tm.tm_sec > 60
	    || tm.tm_hour < 0 || tm.tm_min < 0 || tm.tm_sec < 0)
		return 0;	/* (una fecha rara: 0, y lo de esa línea no vale) */
	tm.tm_mon--;
	return (int64_t)timegm(&tm);
}

static void serie_sin_ceros(const char *s, char *d, size_t cabe)
{
	while (s[0] == '0' && s[1])
		s++;
	copia(d, s, cabe);
}

/* ---- el cerrojo de la autoridad (flock en clientes/.cerrojo; el núcleo de
 * Hispa-64 lo tiene: candados64.cas, llamada 73) ----
 * Quien escribe (la consola: emitir, revocar, la autoridad; el ayudante: la
 * lista de revocados) lo toma entero (LOCK_EX); quien lee index.txt, a medias
 * (LOCK_SH). La consola espera como mucho CERR_CONSOLA_MS (avisando); el
 * ayudante, que es de un hilo y atiende a todos, CERR_AYUDANTE_MS para escribir
 * y nada para leer (si está ocupada, se queda con lo leído antes: «openssl ca»
 * cambia index.txt con dos rename y entre uno y otro no existe). Sin cerrojo
 * (no se abre o flock da otro error): NO se sigue (falla cerrado). Anidable. */
#define CERR_CONSOLA_MS 150000
#define CERR_AYUDANTE_MS 2000
static int cerr_fd = -1, cerr_n, es_consola;
static int cierra_ca_(int modo, int espera_ms)
{
	char r[500];
	int t = 0, avisado = 0;
	if (cerr_n) {
		cerr_n++;
		return 0;
	}
	en_dir(r, sizeof r, ".cerrojo");
	cerr_fd = open(r, O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
	if (cerr_fd < 0)
		return -1;
	for (;;) {
		int e;
		if (flock(cerr_fd, modo | LOCK_NB) == 0)
			break;
		e = errno;
		if ((e != EWOULDBLOCK && e != EAGAIN && e != EINTR) || t >= espera_ms) {
			close(cerr_fd);
			cerr_fd = -1;
			errno = e == EINTR ? EWOULDBLOCK : e;
			return -1;
		}
		if (es_consola && !avisado) {
			avisado = 1;
			printf("PANEL: la autoridad está ocupada por otra orden: espero (como mucho %d s)...\n", espera_ms / 1000);
			fflush(stdout);
			p_apunta("consola: mTLS: la autoridad, ocupada por otra orden: se espera");
		}
		usleep(100000);
		t += 100;
	}
	cerr_n = 1;
	return 0;
}
/* para escribir: 0 bien; -1 no (en err, por qué) */
static int cierra_ca(char *err, size_t cabe)
{
	if (cierra_ca_(LOCK_EX, es_consola ? CERR_CONSOLA_MS : CERR_AYUDANTE_MS) == 0)
		return 0;
	snprintf(err, cabe, "%s", errno == EWOULDBLOCK || errno == EAGAIN ? "la autoridad está ocupada por otra orden (prueba otra vez en un momento)"
									  : "no se puede tomar el cerrojo de la autoridad");
	if (errno != EWOULDBLOCK && errno != EAGAIN) {
		size_t n = strlen(err);
		snprintf(err + n, cabe - n, " (%s)", strerror(errno));
	}
	return -1;
}
static void abre_ca(void)
{
	if (!cerr_n || --cerr_n)
		return;
	if (cerr_fd >= 0)
		close(cerr_fd);
	cerr_fd = -1;
}

static void idx_lee(int forzar)
{
	char r[500], *t, *l, *q;
	struct stat st;
	en_dir(r, sizeof r, "index.txt");
	if (stat(r, &st) == 0 && !forzar && idx_hay && st.st_mtim.tv_sec == idx_visto.st_mtim.tv_sec && st.st_mtim.tv_nsec == idx_visto.st_mtim.tv_nsec
	    && st.st_size == idx_visto.st_size && st.st_ino == idx_visto.st_ino)
		return;
	/* (ha cambiado o no está: a medias con el cerrojo; ocupada, lo de antes) */
	if (cierra_ca_(LOCK_SH, es_consola ? CERR_CONSOLA_MS : 0) < 0) {
		if (access(cli_dir(), F_OK) != 0) {
			nem = 0;
			idx_hay = 0;
		}
		return;
	}
	if (stat(r, &st) < 0) {
		nem = 0;
		idx_hay = 0;
		memset(&idx_visto, 0, sizeof idx_visto);
		abre_ca();
		return;
	}
	idx_visto = st;
	idx_hay = 1;
	nem = 0;
	t = lee_archivo(r, 4 << 20, 0);
	abre_ca();
	if (!t)
		return;
	for (l = strtok_r(t, "\n", &q); l; l = strtok_r(0, "\n", &q)) {
		/* estado \t caduca \t revocado[,motivo] \t serie \t archivo \t /CN=cuenta.aparato */
		char *c[6], *x = l, *cn;
		int k;
		struct emitido *e;
		if (nem == cap_em) {
			struct emitido *n = realloc(EM, (size_t)(cap_em ? cap_em * 2 : 64) * sizeof *EM);
			if (!n) {
				/* (sin memoria: lo leído no vale entero; mejor nada que la mitad) */
				nem = 0;
				break;
			}
			EM = n;
			cap_em = cap_em ? cap_em * 2 : 64;
		}
		e = &EM[nem];
		for (k = 0; k < 6; k++) {
			c[k] = x;
			x = k < 5 ? strchr(x, '\t') : 0;
			if (k < 5 && !x)
				break;
			if (x)
				*x++ = 0;
		}
		if (k < 5 || strlen(c[0]) != 1 || strlen(c[3]) < 1 || strlen(c[3]) >= sizeof e->serie)
			continue;
		cn = strncmp(c[5], "/CN=", 4) ? 0 : c[5] + 4;
		memset(e, 0, sizeof *e);
		e->estado = c[0][0];
		e->caduca = fecha_asn1(c[1]);
		e->revocado = c[2][0] ? fecha_asn1(c[2]) : 0;
		copia(e->serie_idx, c[3], sizeof e->serie_idx);
		serie_sin_ceros(c[3], e->serie, sizeof e->serie);
		if (cn) {
			char *pu = strchr(cn, '.');
			if (pu && (size_t)(pu - cn) < sizeof e->cuenta) {
				memcpy(e->cuenta, cn, (size_t)(pu - cn));
				copia(e->aparato, pu + 1, sizeof e->aparato);
			}
		}
		nem++;
	}
	free(t);
}

static struct emitido *busca_serie(const char *serie)
{
	char s[72];
	int i;
	serie_sin_ceros(serie, s, sizeof s);
	for (i = 0; i < nem; i++)
		if (!strcasecmp(EM[i].serie, s))
			return &EM[i];
	return 0;
}

static int vale_ahora(const struct emitido *e)
{
	return e->estado == 'V' && e->caduca > ahora_s();
}

int cliente_vale_serie(const char *serie)
{
	struct emitido *e;
	if (!serie[0])
		return 0;
	idx_lee(0);
	e = busca_serie(serie);
	return e && vale_ahora(e);
}

/* ---- OPENSSL ---- */
static int openssl(const char *const *args, char *sal, size_t cabe)
{
	const char *argv[40];
	int k = 0;
	argv[k++] = prog("OPENSSL");
	while (*args && k < 39)
		argv[k++] = *args++;
	argv[k] = 0;
	return ejecuta(argv, 0, cli_dir(), sal, cabe, 120);
}

static int pon_cnf(void)
{
	char r[500], t[3000];
	int n = snprintf(t, sizeof t,
			 "# la autoridad de los clientes del Panel Hispa (la escribe «PANEL cliente»; no cambiar a mano)\n"
			 "[ca]\ndefault_ca = hispa\n\n"
			 "[hispa]\ndir = %s\ndatabase = $dir/index.txt\nnew_certs_dir = $dir/emitidos\ncertificate = $dir/ca.pem\n"
			 "private_key = $dir/ca.key\ncrlnumber = $dir/crlnumber\nrand_serial = yes\ndefault_md = sha256\n"
			 "default_days = %d\ndefault_crl_days = %d\npolicy = politica\nunique_subject = no\ncopy_extensions = none\n"
			 "x509_extensions = cliente\nemail_in_dn = no\npreserve = no\n\n"
			 "[politica]\ncommonName = supplied\n\n"
			 "[cliente]\nbasicConstraints = critical, CA:FALSE\nkeyUsage = critical, digitalSignature\n"
			 "extendedKeyUsage = clientAuth\nsubjectKeyIdentifier = hash\nauthorityKeyIdentifier = keyid\n\n"
			 "[ca_ext]\nbasicConstraints = critical, CA:TRUE, pathlen:0\nkeyUsage = critical, keyCertSign, cRLSign\n"
			 "subjectKeyIdentifier = hash\n\n"
			 "[req]\ndistinguished_name = dn\nprompt = no\n\n[dn]\nCN = Panel Hispa\n",
			 cli_dir(), CLI_DIAS, CLI_CRL_DIAS);
	en_dir(r, sizeof r, "ca.cnf");
	return escribe_archivo(r, t, (size_t)n, 0600);
}

static int prepara_dir(void)
{
	char r[500];
	mkdir(p_dir_panel(), 0700);
	if (mkdir(cli_dir(), 0700) < 0 && errno != EEXIST)
		return -1;
	chmod(cli_dir(), 0700);
	en_dir(r, sizeof r, "emitidos");
	mkdir(r, 0700);
	en_dir(r, sizeof r, "tmp");
	mkdir(r, 0700);
	return pon_cnf();
}

/* lo de tmp/, fuera (la clave del cliente, antes con ceros encima) */
static void limpia_tmp(void)
{
	static const char *const N[] = { "tmp/clave.pem", "tmp/pide.pem", "tmp/cert.pem", "tmp/cert.p12", "tmp/clave.txt", "tmp/crl.pem", 0 };
	int i;
	for (i = 0; N[i]; i++) {
		char r[500];
		struct stat st;
		int fd;
		en_dir(r, sizeof r, N[i]);
		fd = open(r, O_WRONLY | O_NOFOLLOW | O_CLOEXEC);
		if (fd >= 0) {
			if (fstat(fd, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 0 && st.st_size < (1 << 20)) {
				char z[4096];
				off_t k;
				memset(z, 0, sizeof z);
				for (k = 0; k < st.st_size; k += (off_t)sizeof z)
					if (write(fd, z, sizeof z) < 0)
						break;
				fsync(fd);
			}
			close(fd);
		}
		unlink(r);
	}
}

/* un archivo de la autoridad, a la vista del nginx del panel (si cambia) */
static int publica(const char *de, const char *a)
{
	char r[500], d[500];
	size_t n = 0, m = 0;
	char *t, *u;
	int x = 0;
	en_dir(r, sizeof r, de);
	t = lee_archivo(r, 1 << 20, &n);
	if (!t)
		return -1;
	snprintf(d, sizeof d, "%s/nginx-panel", p_conf());
	mkdir(p_conf(), 0755);
	chmod(p_conf(), 0755);
	mkdir(d, 0755);
	chmod(d, 0755);
	u = lee_archivo(a, 1 << 20, &m);
	if (!u || m != n || memcmp(t, u, n)) {
		x = escribe_archivo(a, t, n, 0644);
		if (x == 0)
			chmod(a, 0644);
	}
	free(t);
	free(u);
	return x;
}

/* la lista de revocados nueva (CLI_CRL_DIAS; en las pruebas del anfitrión, los
 * segundos de HISPA_PANEL_CRL_S), y a la vista del nginx del panel */
static int crl_haz_(char *err, size_t cabe);
static int crl_haz(char *err, size_t cabe)
{
	int x;
	if (cierra_ca(err, cabe) < 0)
		return -1;
	x = crl_haz_(err, cabe);
	abre_ca();
	return x;
}

static int crl_haz_(char *err, size_t cabe)
{
	char sal[4000], r[500], t[40], seg[16];
	const char *e = p_env("HISPA_PANEL_CRL_S");
	int64_t dura = e && atoi(e) > 0 ? atoi(e) : (int64_t)CLI_CRL_DIAS * 86400;
	const char *a1[] = { "ca", "-config", "ca.cnf", "-gencrl", "-crldays", "30", "-out", "tmp/crl.pem", 0 };
	const char *a2[] = { "ca", "-config", "ca.cnf", "-gencrl", "-crlsec", seg, "-out", "tmp/crl.pem", 0 };
	int n;
	snprintf(seg, sizeof seg, "%lld", (long long)dura);
	if (pon_cnf() < 0 || openssl(e && atoi(e) > 0 ? a2 : a1, sal, sizeof sal) != 0) {
		snprintf(err, cabe, "OPENSSL no hace la lista de revocados: %s", sal);
		limpia_tmp();
		return -1;
	}
	{
		char a[500], b[500];
		en_dir(a, sizeof a, "tmp/crl.pem");
		en_dir(b, sizeof b, "crl.pem");
		if (rename(a, b) < 0) {
			snprintf(err, cabe, "no se puede guardar la lista de revocados: %s", strerror(errno));
			return -1;
		}
	}
	n = snprintf(t, sizeof t, "%lld\n", (long long)(ahora_s() + dura));
	en_dir(r, sizeof r, "crl-hasta.txt");
	escribe_archivo(r, t, (size_t)n, 0600);
	if (publica("crl.pem", cliente_crl_publica()) < 0) {
		snprintf(err, cabe, "no se puede poner la lista de revocados en %s: %s", cliente_crl_publica(), strerror(errno));
		return -1;
	}
	return 0;
}

static int64_t crl_hasta(void)
{
	char r[500], *t;
	int64_t h;
	en_dir(r, sizeof r, "crl-hasta.txt");
	t = lee_archivo(r, 64, 0);
	h = t ? atoll(t) : 0;
	free(t);
	return h;
}

/* con nginx delante y el mTLS puesto: que lo lea (nginx -t y recarga) */
static void recarga_si_hace_falta(const char *por)
{
	char m[4300], r[500];
	snprintf(r, sizeof r, "%s/nginx-panel/nginx.conf", p_conf());
	if (access(r, F_OK) != 0)
		return;
	if (panel_nginx_al_dia(m, sizeof m) < 0)
		p_apunta("mTLS: %s; el nginx del panel no la coge: %s", por, m);
}

static int crl_nueva_al_arrancar;
static int huerfanos(void);

void cliente_tic(void)
{
	static int64_t proxima;
	const char *e = p_env("HISPA_PANEL_CRL_TIC_S");
	int64_t ah = ahora_s(), cada = e && atoi(e) > 0 ? atoi(e) : 3600;
	char err[4200];
	if (crl_nueva_al_arrancar) {
		/* (la lista nueva de al arrancar: si el nginx del panel ya estaba en
		 * marcha —se ha reiniciado solo el ayudante—, que la lea; si no, la
		 * leerá al arrancar) */
		char m[4300], r[500];
		crl_nueva_al_arrancar = 0;
		snprintf(r, sizeof r, "%s/nginx-panel/nginx.conf", p_conf());
		if (access(r, F_OK) == 0 && panel_nginx_si_va(m, sizeof m) < 0)
			p_apunta("mTLS: la lista de revocados nueva de al arrancar; el nginx del panel no la coge: %s", m);
	}
	{
		/* (MT-3) en «fuera», si el puerto se abre a todos (o se cierra) por otro
		 * camino (ADMIN SEGURIDAD, a mano), la configuración de nginx, otra vez:
		 * cada 10 s, lo que dice el cortafuegos contra lo que hay escrito en
		 * nginx.conf (no contra lo visto antes: la conf la escribe también la
		 * consola). El ayudante, además, lo mira en cada petición */
		static int64_t fuera_mirado;
		static int fuera_avisado = -1, fuera_pendiente;
		if (strcmp(panel_cliente(), "fuera"))
			fuera_pendiente = 0;
		else if (ah - fuera_mirado >= 10) {
			char r[500], *t;
			int v = cliente_fuera_vale(), escrita;
			fuera_mirado = ah;
			snprintf(r, sizeof r, "%s/nginx-panel/nginx.conf", p_conf());
			t = lee_archivo(r, 1 << 20, 0);
			if (t) {
				escrita = strstr(t, "        100.64.0.0/10 1;\n") != 0;
				free(t);
				/* (F-4) si nginx no la cogió (nginx -t falla), nginx.conf ya
				 * está escrita pero sigue la de antes en marcha: otra vez en
				 * cada repaso hasta que la coja (avisando una vez) */
				if (escrita != v || fuera_pendiente) {
					char m[4300];
					if (fuera_avisado != v)
						p_apunta("mTLS: «fuera»: el puerto del panel %s; la configuración del nginx del panel, otra vez",
							 v ? "está abierto solo al túnel: el túnel, sin certificado" : "ya no está abierto solo al túnel: nadie sin certificado (como «exigido»)");
					fuera_avisado = v;
					if (panel_nginx_al_dia(m, sizeof m) < 0) {
						if (!fuera_pendiente)
							p_apunta("mTLS: «fuera» y el cortafuegos; el nginx del panel no la coge (otra vez cada 10 s; el ayudante ya pide el certificado): %.300s", m);
						fuera_pendiente = 1;
					} else {
						if (fuera_pendiente)
							p_apunta("mTLS: «fuera» y el cortafuegos: el nginx del panel, por fin con la configuración nueva");
						fuera_pendiente = 0;
					}
				}
			}
		}
	}
	{
		static int64_t huerf_mirado;
		if (ah - huerf_mirado >= 10) {
			huerf_mirado = ah;
			if (huerfanos() > 0 && strcmp(panel_cliente(), "apagado"))
				recarga_si_hace_falta("certificados de cuentas que ya no son de administrador, revocados");
		}
	}
	if (!proxima)
		proxima = ah + (e && atoi(e) > 0 ? cada : 60);	/* (la primera, al minuto; en las pruebas, lo que digan) */
	if (ah < proxima)
		return;
	proxima = ah + cada;
	if (!hay_ca() || crl_hasta() - ah > CLI_CRL_MARGEN)
		return;
	if (crl_haz(err, sizeof err) < 0) {
		p_apunta("mTLS: la lista de revocados de los certificados de cliente no se ha podido poner al día: %s (otra vez en un minuto)", err);
		proxima = ah + (cada < 60 ? cada : 60);
		return;
	}
	p_apunta("mTLS: la lista de revocados de los certificados de cliente, al día (vale %d días)", CLI_CRL_DIAS);
	if (strcmp(panel_cliente(), "apagado"))
		recarga_si_hace_falta("la lista de revocados, al día");
}

void cliente_al_arrancar(void)
{
	char err[4200];
	if (!hay_ca()) {
		if (strcmp(panel_cliente(), "apagado"))
			p_apunta("mTLS: el modo es «%s» pero no está la autoridad de los clientes (%s): el nginx del panel no la encuentra y no deja "
				 "entrar a nadie (falla cerrado). En la consola: ADMIN PANEL cliente modo apagado (y luego cliente ca), o restaura la copia de %s",
				 panel_cliente(), cli_dir(), cli_dir());
		return;
	}
	if (cierra_ca(err, sizeof err) < 0) {
		p_apunta("mTLS: al arrancar: %s; la lista de revocados, en el siguiente repaso", err);
		return;
	}
	prepara_dir();
	if (publica("ca.pem", cliente_ca_publica()) < 0)
		p_apunta("mTLS: no se puede poner el certificado de la autoridad en %s: %s", cliente_ca_publica(), strerror(errno));
	if (crl_hasta() - ahora_s() <= CLI_CRL_MARGEN) {
		if (crl_haz(err, sizeof err) < 0)
			p_apunta("mTLS: al arrancar, la lista de revocados no se ha podido poner al día: %s", err);
		else {
			p_apunta("al arrancar: mTLS: la lista de revocados de los certificados de cliente, al día (vale %d días)", CLI_CRL_DIAS);
			crl_nueva_al_arrancar = strcmp(panel_cliente(), "apagado") != 0;
		}
	} else
		publica("crl.pem", cliente_crl_publica());
	idx_lee(1);
	abre_ca();
}

/* ---- la consola ---- */
static void fecha_txt(int64_t t, char *d, size_t cabe)
{
	time_t x = (time_t)t;
	struct tm tm;
	gmtime_r(&x, &tm);
	strftime(d, cabe, "%Y-%m-%d", &tm);
}

static int es_admin(const char *cuenta, unsigned *uid)
{
	cu_usuario u[CU_MAX];
	int n = cu_lee(u, CU_MAX), k;
	k = n > 0 && nombre_valido(cuenta, 23) ? cu_busca(u, n, cuenta) : -1;
	if (k < 0 || !u[k].admin)
		return 0;
	if (uid)
		*uid = u[k].uid;
	return 1;
}

static int c_ca(void)
{
	char sal[4000], cn[80], id[9], r[500], err[4200], h[100] = "?";
	const char *a[] = { "req", "-config", "ca.cnf", "-new", "-x509", "-extensions", "ca_ext", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1",
			    "-nodes", "-sha256", "-days", "3650", "-keyout", "ca.key", "-out", "ca.pem", "-subj", cn, 0 };
	char *t;
	if (hay_ca()) {
		printf("PANEL: la autoridad de los clientes del panel ya está hecha (%s). «ADMIN PANEL cliente estado» la enseña.\n", cli_dir());
		return 0;
	}
	if (!hay_prog("OPENSSL")) {
		printf("PANEL: hace falta la orden OPENSSL (paquete «acme»: ADMIN ACTUALIZAR instala-cd).\n");
		return 1;
	}
	mkdir(p_dir_panel(), 0700);
	if (mkdir(cli_dir(), 0700) < 0 && errno != EEXIST) {
		printf("PANEL: no se puede preparar %s: %s\n", cli_dir(), strerror(errno));
		return 1;
	}
	azar_hex(id, 4);
	snprintf(cn, sizeof cn, "/CN=Panel Hispa - clientes (%s)", id);
	if (cierra_ca(err, sizeof err) < 0) {
		printf("PANEL: %s.\n", err);
		return 1;
	}
	if (prepara_dir() < 0) {
		abre_ca();
		printf("PANEL: no se puede preparar %s: %s\n", cli_dir(), strerror(errno));
		return 1;
	}
	if (hay_ca() || openssl(a, sal, sizeof sal) != 0) {
		abre_ca();
		printf("PANEL: OPENSSL no hace la autoridad: %s\n", hay_ca() ? "ya está hecha" : sal);
		return 1;
	}
	en_dir(r, sizeof r, "ca.key");
	chmod(r, 0600);
	en_dir(r, sizeof r, "index.txt");
	escribe_archivo(r, "", 0, 0600);
	en_dir(r, sizeof r, "index.txt.attr");
	escribe_archivo(r, "unique_subject = no\n", 20, 0600);
	en_dir(r, sizeof r, "crlnumber");
	escribe_archivo(r, "1000\n", 5, 0600);
	if (crl_haz(err, sizeof err) < 0 || publica("ca.pem", cliente_ca_publica()) < 0) {
		abre_ca();
		printf("PANEL: la autoridad está hecha, pero: %s\n", err);
		return 1;
	}
	abre_ca();
	en_dir(r, sizeof r, "ca.pem");
	t = lee_archivo(r, 1 << 20, 0);
	if (t)
		huella_pem(t, h, sizeof h);
	free(t);
	p_apunta("consola: mTLS: la autoridad de los clientes del panel, hecha (%s; huella SHA-256 %s)", cn + 4, h);
	printf("Hecha la autoridad de los certificados de cliente del panel («%s», P-256, 10 años).\n"
	       "  Su clave: %s/ca.key (solo la lee el administrador: no sale de este equipo).\n"
	       "  Su huella SHA-256: %s\n"
	       "Ahora: «ADMIN PANEL cliente nuevo CUENTA APARATO» para cada navegador, y luego «ADMIN PANEL cliente modo exigido».\n",
	       cn + 4, cli_dir(), h);
	return 0;
}

static void clave_p12(char *d)
{
	static const char A[] = "abcdefghijkmnpqrstuvwxyz23456789";
	uint8_t b[20];
	int i, k = 0;
	if (azar(b, sizeof b) < 0)
		abort();
	for (i = 0; i < 20; i++) {
		if (i && i % 5 == 0)
			d[k++] = '-';
		d[k++] = A[b[i] & 31];
	}
	d[k] = 0;
	crypto_wipe(b, sizeof b);
}

/* uno nuevo para CUENTA.APARATO: 0 bien (y su serie en serie_nueva) */
static int emite_(const char *cuenta, const char *aparato, int dias, int compatible, char *serie_nueva, size_t cs);
static int emite(const char *cuenta, const char *aparato, int dias, int compatible, char *serie_nueva, size_t cs)
{
	char err[300];
	int x;
	/* (prepara_dir, dentro: reescribe ca.cnf, y dos a la vez se pisaban) */
	if (!hay_ca()) {
		printf("PANEL: aún no está la autoridad de los clientes: «ADMIN PANEL cliente ca».\n");
		return -1;
	}
	if (cierra_ca(err, sizeof err) < 0) {
		printf("PANEL: %s.\n", err);
		return -1;
	}
	x = emite_(cuenta, aparato, dias, compatible, serie_nueva, cs);
	abre_ca();
	return x;
}

static int emite_(const char *cuenta, const char *aparato, int dias, int compatible, char *serie_nueva, size_t cs)
{
	char sal[4000], subj[80], nd[16], nombre[120], clave[40], r[500], dest[700], fe[16], ser[80] = "";
	unsigned uid = 0;
	const char *a1[] = { "req", "-config", "ca.cnf", "-new", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:prime256v1", "-nodes",
			     "-keyout", "tmp/clave.pem", "-out", "tmp/pide.pem", "-subj", subj, 0 };
	const char *a2[] = { "ca", "-config", "ca.cnf", "-batch", "-notext", "-days", nd, "-in", "tmp/pide.pem", "-out", "tmp/cert.pem", 0 };
	const char *a3[] = { "x509", "-in", "tmp/cert.pem", "-noout", "-serial", 0 };
	const char *a4[] = { "pkcs12", "-export", "-inkey", "tmp/clave.pem", "-in", "tmp/cert.pem", "-name", nombre, "-passout", "file:tmp/clave.txt",
			     "-out", "tmp/cert.p12", 0 };
	const char *a5[] = { "pkcs12", "-export", "-inkey", "tmp/clave.pem", "-in", "tmp/cert.pem", "-name", nombre, "-passout", "file:tmp/clave.txt",
			     "-keypbe", "PBE-SHA1-3DES", "-certpbe", "PBE-SHA1-3DES", "-macalg", "sha1", "-out", "tmp/cert.p12", 0 };
	struct emitido *e;
	char *p12;
	size_t np12 = 0;
	int fd, i;
	if (!es_admin(cuenta, &uid)) {
		printf("PANEL: «%s» no es una cuenta de administrador (USUARIOS: la lista). El certificado es para entrar con esa cuenta.\n", cuenta);
		return -1;
	}
	if (!aparato_valido(aparato)) {
		printf("PANEL: «%s» no vale como nombre del aparato: letras minúsculas sin acentos, cifras y «-» (no al principio), de 1 a 16 (ejemplos: movil, portatil-2).\n",
		       aparato);
		return -1;
	}
	if (dias < 1 || dias > CLI_DIAS_MAX) {
		printf("PANEL: los días, de 1 a %d.\n", CLI_DIAS_MAX);
		return -1;
	}
	if (!hay_ca()) {
		printf("PANEL: aún no está la autoridad de los clientes: «ADMIN PANEL cliente ca».\n");
		return -1;
	}
	{
		/* (MT-4) la lista de lo emitido solo crece: antes de que no se pueda leer entera, se dice */
		struct stat st;
		en_dir(r, sizeof r, "index.txt");
		if (stat(r, &st) == 0 && st.st_size > CLI_IDX_MAX) {
			printf("PANEL: la lista de lo emitido (%s, %lld octetos) es demasiado larga para seguir emitiendo sin perder la cuenta.\n"
			       "Haz una autoridad nueva (guarda %s aparte, «ADMIN PANEL cliente modo apagado», bórrala y «cliente ca»).\n",
			       r, (long long)st.st_size, cli_dir());
			return -1;
		}
	}
	if (prepara_dir() < 0) {
		printf("PANEL: no se puede preparar %s: %s\n", cli_dir(), strerror(errno));
		return -1;
	}
	limpia_tmp();
	snprintf(subj, sizeof subj, "/CN=%s.%s", cuenta, aparato);
	snprintf(nd, sizeof nd, "%d", dias);
	snprintf(nombre, sizeof nombre, "Panel Hispa (%s.%s)", cuenta, aparato);
	if (openssl(a1, sal, sizeof sal) != 0 || openssl(a2, sal, sizeof sal) != 0 || openssl(a3, ser, sizeof ser) != 0 || strncmp(ser, "serial=", 7)) {
		printf("PANEL: OPENSSL no hace el certificado: %s\n", sal);
		limpia_tmp();
		return -1;
	}
	ser[strcspn(ser, "\r\n")] = 0;
	clave_p12(clave);
	en_dir(r, sizeof r, "tmp/clave.txt");
	if (escribe_archivo(r, clave, strlen(clave), 0600) < 0 || openssl(compatible ? a5 : a4, sal, sizeof sal) != 0) {
		printf("PANEL: OPENSSL no hace el .p12: %s\n", sal);
		limpia_tmp();
		crypto_wipe(clave, sizeof clave);
		return -1;
	}
	en_dir(r, sizeof r, "tmp/cert.p12");
	p12 = lee_archivo(r, 1 << 20, &np12);
	limpia_tmp();
	idx_lee(1);
	e = busca_serie(ser + 7);
	if (!p12 || !e) {
		printf("PANEL: el certificado no aparece en la lista de lo emitido (%s)\n", ser + 7);
		free(p12);
		crypto_wipe(clave, sizeof clave);
		return -1;
	}
	/* a la casa de la cuenta (de ahí se baja por SFTP), sin pisar nada ni seguir enlaces */
	for (i = 0; i < 100; i++) {
		if (i)
			snprintf(dest, sizeof dest, "%s/%s/panel-%s.%s-%d.p12", p_casa(), cuenta, cuenta, aparato, i);
		else
			snprintf(dest, sizeof dest, "%s/%s/panel-%s.%s.p12", p_casa(), cuenta, cuenta, aparato);
		fd = open(dest, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
		if (fd >= 0 || errno != EEXIST)
			break;
	}
	if (fd < 0 || escribe_todo(fd, p12, np12) < 0 || fsync(fd) < 0) {
		printf("PANEL: el certificado está hecho (serie %s) pero no se puede escribir en %s: %s. Revócalo: ADMIN PANEL cliente quita %s\n", e->serie, dest,
		       strerror(errno), e->serie);
		if (fd >= 0) {
			close(fd);
			unlink(dest);
		}
		free(p12);
		crypto_wipe(clave, sizeof clave);
		return -1;
	}
	if (!p_prueba() && geteuid() == 0)
		(void)!fchown(fd, uid, uid);	/* (en Linux; en Hispa-64 lo dice la ruta) */
	close(fd);
	free(p12);
	fecha_txt(e->caduca, fe, sizeof fe);
	copia(serie_nueva, e->serie, cs);
	p_apunta("consola: mTLS: certificado de cliente «%s.%s» (serie %s, hasta el %s%s), en %s", cuenta, aparato, e->serie, fe, compatible ? ", compatible" : "", dest);
	printf("Hecho el certificado de cliente «%s.%s» para entrar en el panel como «%s».\n"
	       "  Serie: %s\n  Vale hasta: %s (%d días)\n  El archivo: %s%s\n"
	       "  La clave del archivo (sale SOLO AHORA; apúntala): %s\n"
	       "Bájalo por SFTP (sftp %s@ESTE-EQUIPO, «get %s»), instálalo en el navegador con esa clave\n"
	       "(docs/64/PANEL.md §16) y BÓRRALO de aquí después («rm %s»).\n",
	       cuenta, aparato, cuenta, e->serie, fe, dias, dest, compatible ? " (compatible: 3DES y SHA-1, para iPhone y Mac viejos)" : "", clave, cuenta,
	       strrchr(dest, '/') + 1, strrchr(dest, '/') + 1);
	crypto_wipe(clave, sizeof clave);
	fflush(stdout);
	return 0;
}

static int revoca_(struct emitido *e, const char *motivo, char *err, size_t cabe);
static int revoca(struct emitido *e, const char *motivo, char *err, size_t cabe)
{
	int x;
	if (cierra_ca(err, cabe) < 0)
		return -1;
	x = revoca_(e, motivo, err, cabe);
	abre_ca();
	return x;
}

static int revoca_(struct emitido *e, const char *motivo, char *err, size_t cabe)
{
	char sal[4000], f[200];
	const char *a[] = { "ca", "-config", "ca.cnf", "-revoke", f, "-crl_reason", motivo, 0 };
	snprintf(f, sizeof f, "emitidos/%s.pem", e->serie_idx);
	if (strspn(e->serie_idx, "0123456789ABCDEFabcdef") != strlen(e->serie_idx)) {
		snprintf(err, cabe, "serie rara");
		return -1;
	}
	if (pon_cnf() < 0 || openssl(a, sal, sizeof sal) != 0) {
		snprintf(err, cabe, "OPENSSL no lo revoca: %s", sal);
		return -1;
	}
	if (crl_haz(err, cabe) < 0)
		return -1;
	idx_lee(1);
	return 0;
}

/* (MT-5) los certificados que siguen valiendo de una cuenta que se ha borrado o
 * que ya no es de administrador: revocados (si la misma cuenta se hiciera otra
 * vez, para otra persona, el certificado viejo no le serviría a nadie más).
 * Revocar no tiene vuelta, así que (F-2, auditoría de Claude 1) solo con la
 * base de cuentas leída entera y bien: ni con un error, ni con alguna línea
 * que cu_lee se salta sin decir nada (nombre raro, uid que no es un número,
 * una línea demasiado larga), ni con CU_MAX cuentas (cu_lee corta ahí: las de
 * detrás «no existirían»). Y visto DOS repasos seguidos (10 s y 20 s): quitar
 * y devolver ADMIN en un momento no revoca. (F-3) Como mucho HUERF_TOPE por
 * repaso, con el cerrojo una vez y una sola lista de revocados al final (el
 * ayudante es un solo hilo: el panel no se queda sin atender) */
#define HUERF_TOPE 4
#define HUERF_VISTOS 64

/* 1 si la base de cuentas se ha leído entera y sin líneas raras */
static int base_entera(int n)
{
	FILE *f;
	char l[512];
	int raras = 0, buenas = 0;
	if (n < 0 || n >= CU_MAX)
		return 0;
	f = fopen(CU_BASE, "r");
	if (!f)
		return 0;
	while (fgets(l, sizeof l, f)) {
		char *dp, *uid;
		size_t ll = strlen(l);
		if (ll && l[ll - 1] != '\n' && !feof(f)) {
			raras++;	/* (más larga que lo que lee cu_lee) */
			break;
		}
		l[strcspn(l, "\r\n")] = 0;
		if (!l[0] || l[0] == '#')
			continue;
		dp = strchr(l, ':');
		if (!dp) {
			raras++;
			continue;
		}
		*dp = 0;
		uid = dp + 1;
		uid[strcspn(uid, ":")] = 0;
		if (!cu_nombre_valido(l) || !uid[0] || strspn(uid, "0123456789") != strlen(uid))
			raras++;
		else if (atoi(uid) >= CU_PRIMER_UID)
			buenas++;
	}
	if (ferror(f))
		raras++;
	fclose(f);
	return !raras && buenas == n;
}

static int huerfanos(void)
{
	static char vistos[HUERF_VISTOS][72];	/* las series candidatas del repaso de antes */
	static int nvistos;
	char ahora_v[HUERF_VISTOS][72], hechos_s[HUERF_TOPE][72], cns[HUERF_TOPE][50], err[4200], sal[4000], f[200];
	int ahora_n = 0, nh = 0, i, j, k, sin[HUERF_TOPE];
	cu_usuario u[CU_MAX];
	int n = cu_lee(u, CU_MAX);
	if (!hay_ca())
		return 0;
	if (!base_entera(n)) {
		nvistos = 0;	/* (se empieza otra vez a contar) */
		return 0;
	}
	idx_lee(0);
	for (i = 0; i < nem && ahora_n < HUERF_VISTOS; i++) {
		if (EM[i].estado != 'V' || !EM[i].cuenta[0])
			continue;
		k = cu_busca(u, n, EM[i].cuenta);
		if (k >= 0 && u[k].admin)
			continue;
		copia(ahora_v[ahora_n++], EM[i].serie_idx, 72);
	}
	/* los que ya estaban en el repaso de antes: esos, sí (como mucho HUERF_TOPE) */
	if (ahora_n && nvistos) {
		const char *a[] = { "ca", "-config", "ca.cnf", "-revoke", f, "-crl_reason", "cessationOfOperation", 0 };
		if (cierra_ca(err, sizeof err) < 0) {
			p_apunta("mTLS: certificados de cuentas que ya no son de administrador: %s (otra vez en el siguiente repaso)", err);
			goto guarda;
		}
		idx_lee(1);
		if (pon_cnf() < 0) {
			abre_ca();
			goto guarda;
		}
		for (i = 0; i < ahora_n && nh < HUERF_TOPE; i++) {
			struct emitido *e;
			for (j = 0; j < nvistos && strcmp(vistos[j], ahora_v[i]); j++)
				;
			if (j == nvistos || !(e = busca_serie(ahora_v[i])) || e->estado != 'V')
				continue;
			if (strspn(e->serie_idx, "0123456789ABCDEFabcdef") != strlen(e->serie_idx))
				continue;
			snprintf(f, sizeof f, "emitidos/%s.pem", e->serie_idx);
			k = cu_busca(u, n, e->cuenta);
			snprintf(cns[nh], sizeof cns[nh], "%s.%s", e->cuenta, e->aparato);
			copia(hechos_s[nh], e->serie, sizeof hechos_s[nh]);
			sin[nh] = k < 0;
			if (openssl(a, sal, sizeof sal) != 0) {
				p_apunta("mTLS: «%s» %s, pero su certificado (serie %s) no se ha podido revocar: OPENSSL: %.300s", e->cuenta, k < 0 ? "ya no existe" : "ya no es de administrador", e->serie, sal);
				break;
			}
			nh++;
		}
		if (nh && crl_haz(err, sizeof err) < 0)
			p_apunta("mTLS: certificados revocados, pero la lista de revocados no se ha podido rehacer: %s (otra vez en un minuto)", err);
		idx_lee(1);
		abre_ca();
		for (i = 0; i < nh; i++) {
			char cu[24];
			copia(cu, cns[i], sizeof cu);
			cu[strcspn(cu, ".")] = 0;
			p_apunta("mTLS: «%s» %s: su certificado de cliente «%s» (serie %s), revocado", cu, sin[i] ? "ya no existe" : "ya no es de administrador", cns[i], hechos_s[i]);
		}
	}
guarda:
	for (i = 0; i < ahora_n; i++)
		copia(vistos[i], ahora_v[i], 72);
	nvistos = ahora_n;
	return nh;
}

/* SERIE (con o sin ceros) o CUENTA.APARATO (si hay uno solo que valga) */
static struct emitido *elige(const char *que)
{
	struct emitido *e = 0;
	int i, n = 0;
	idx_lee(1);
	if (strspn(que, "0123456789ABCDEFabcdef") == strlen(que) && que[0])
		return busca_serie(que);
	for (i = 0; i < nem; i++) {
		char cn[60];
		snprintf(cn, sizeof cn, "%s.%s", EM[i].cuenta, EM[i].aparato);
		if (!strcmp(cn, que) && EM[i].estado == 'V') {
			e = &EM[i];
			n++;
		}
	}
	if (n > 1) {
		printf("PANEL: hay %d certificados de «%s» sin revocar: di cuál con su serie («ADMIN PANEL cliente lista»).\n", n, que);
		return 0;
	}
	return e;
}

static int c_lista(void)
{
	int i, v = 0;
	idx_lee(1);
	if (!hay_ca()) {
		printf("PANEL: aún no está la autoridad de los clientes: «ADMIN PANEL cliente ca».\n");
		return 1;
	}
	printf("Los certificados de cliente del panel (modo: %s):\n", panel_cliente());
	if (!nem)
		printf("  (ninguno)\n");
	for (i = 0; i < nem; i++) {
		char fe[16], cn[60];
		const char *est = EM[i].estado == 'R' ? "✖ revocado" : vale_ahora(&EM[i]) ? "✔ vale" : "✖ caducado";
		fecha_txt(EM[i].caduca, fe, sizeof fe);
		snprintf(cn, sizeof cn, "%s.%s", EM[i].cuenta, EM[i].aparato);
		printf("  %-28s serie %-42s hasta %s  %s\n", cn, EM[i].serie, fe, est);
		v += vale_ahora(&EM[i]);
	}
	printf("%d que valen.\n", v);
	return 0;
}

static int c_estado(void)
{
	char r[500], h[100] = "?", fe[16] = "?";
	char *t;
	int i, v = 0;
	int64_t ch = crl_hasta();
	printf("Entrar al panel con certificado de cliente (mTLS): modo «%s»", panel_cliente());
	if (!strcmp(panel_cliente(), "apagado"))
		printf(" (como antes: basta la contraseña y el 2FA).\n");
	else if (!strcmp(panel_cliente(), "exigido"))
		printf(" (sin un certificado bueno, el panel ni contesta; además, la contraseña y el 2FA).\n");
	else {
		printf(" (exigido salvo desde:");
		if (cliente_fuera_vale())
			for (i = 0; EXENTAS_TUNEL[i]; i++)
				printf(" %s", EXENTAS_TUNEL[i]);
		else
			printf(" nadie: el panel no está abierto solo al túnel, así que es como «exigido»");
		printf(").\n");
	}
	if (!hay_ca()) {
		printf("  Aún no está la autoridad: «ADMIN PANEL cliente ca».\n");
		return 0;
	}
	en_dir(r, sizeof r, "ca.pem");
	t = lee_archivo(r, 1 << 20, 0);
	if (t)
		huella_pem(t, h, sizeof h);
	free(t);
	idx_lee(1);
	for (i = 0; i < nem; i++)
		v += vale_ahora(&EM[i]);
	if (ch)
		fecha_txt(ch, fe, sizeof fe);
	printf("  La autoridad: %s (huella SHA-256 %s).\n  Certificados que valen: %d (de %d emitidos).\n  La lista de revocados vale hasta el %s (se renueva sola).\n", cli_dir(), h, v,
	       nem, fe);
	{
		/* (MT-8) los .p12 que siguen en las casas: con el archivo y su clave,
		 * cualquiera tiene el certificado */
		cu_usuario u[CU_MAX];
		int n = cu_lee(u, CU_MAX), k, hay = 0;
		for (k = 0; k < n; k++) {
			char d[400];
			DIR *dd;
			struct dirent *de;
			snprintf(d, sizeof d, "%s/%s", p_casa(), u[k].nombre);
			dd = opendir(d);
			if (!dd)
				continue;
			while ((de = readdir(dd))) {
				size_t l = strlen(de->d_name);
				if (!strncmp(de->d_name, "panel-", 6) && l > 4 && !strcmp(de->d_name + l - 4, ".p12")) {
					if (!hay++)
						printf("  Ojo: siguen en las casas (bájalos por SFTP y bórralos; con el archivo y su clave, cualquiera tiene el certificado):\n");
					printf("    %s/%s\n", d, de->d_name);
				}
			}
			closedir(dd);
		}
	}
	return 0;
}

static int c_modo(const char *m)
{
	char antes[12], msg[4300];
	int i, v = 0;
	if (!cliente_modo_valido(m)) {
		printf("PANEL: el modo, «apagado», «exigido» o «fuera».\n");
		return 2;
	}
	if (strcmp(m, "apagado")) {
		char r[500];
		if (!hay_ca()) {
			printf("PANEL: aún no está la autoridad de los clientes: «ADMIN PANEL cliente ca» y «ADMIN PANEL cliente nuevo CUENTA APARATO».\n");
			return 1;
		}
		/* (MT-1) sin nginx delante, el certificado no llega nunca (PANELD no
		 * tiene TLS: solo su socket de Unix, para el nginx del panel) y el
		 * ayudante lo exigiría: nadie entraría por la web */
		snprintf(r, sizeof r, "%s/nginx-panel/nginx.conf", p_conf());
		if (access(r, F_OK) != 0 || !hay_prog("NGINX")) {
			printf("PANEL: aún no hay nginx delante del panel: sin él, el certificado no llega y no entraría nadie. Primero «ADMIN PANEL nginx».\n");
			return 1;
		}
		/* (MT-3) «fuera» exime por dirección (100.64.0.0/10, que es también el
		 * CGNAT de los operadores): solo con el puerto abierto solo al túnel */
		if (!strcmp(m, "fuera") && !cliente_fuera_vale()) {
			printf("PANEL: «fuera» no: el panel no está abierto solo al túnel (o no se puede leer el cortafuegos del núcleo). «fuera» deja entrar sin\n"
			       "certificado a las direcciones del túnel (100.64.0.0/10), que también usan operadores con CGNAT y que cualquiera de la red de casa\n"
			       "se puede poner. Abierto a Internet o a la red de casa, «exigido»; o «ADMIN PANEL desde tunel» y entonces «fuera».\n");
			return 1;
		}
		idx_lee(1);
		for (i = 0; i < nem; i++)
			v += vale_ahora(&EM[i]);
		if (!strcmp(m, "exigido") && !v) {
			/* (no te dejo fuera: sin ningún certificado que valga, nadie entraría) */
			printf("PANEL: no hay ningún certificado de cliente que valga: con «exigido» no entraría nadie. Primero «ADMIN PANEL cliente nuevo CUENTA APARATO» (e instálalo).\n");
			return 1;
		}
		cliente_al_arrancar();	/* (lo publicado y la lista de revocados, al día) */
	}
	copia(antes, panel_cliente(), sizeof antes);
	if (panel_cliente_pon(m) < 0) {
		printf("PANEL: no se puede guardar panel.txt: %s\n", strerror(errno));
		return 1;
	}
	{
		char r[500];
		snprintf(r, sizeof r, "%s/nginx-panel/nginx.conf", p_conf());
		if (access(r, F_OK) != 0 || !hay_prog("NGINX")) {
			/* (solo «apagado» llega aquí sin nginx) */
			p_apunta("consola: mTLS: el modo, «%s» (aún sin nginx delante del panel)", m);
			printf("PANEL: el modo, «%s».\n", m);
			return 0;
		}
	}
	if (panel_nginx_al_dia(msg, sizeof msg) < 0) {
		/* nginx no la acepta: como estaba */
		panel_cliente_pon(antes);
		panel_nginx_al_dia(msg + 2000, sizeof msg - 2000);
		printf("PANEL: no se puede: %s. Se queda «%s».\n", msg, antes);
		return 1;
	}
	p_apunta("consola: mTLS: el modo del certificado de cliente, «%s» (antes «%s»); %s", m, antes, msg);
	if (!strcmp(m, "apagado"))
		printf("PANEL: el certificado de cliente, apagado: para entrar basta otra vez la contraseña y el 2FA. %s\n", msg);
	else
		printf("PANEL: el modo, «%s»: %s. %s\n"
		       "Si te quedas fuera: por SSH o en la consola del servidor, «ADMIN PANEL cliente modo apagado».\n",
		       m, !strcmp(m, "exigido") ? "sin un certificado de cliente bueno, el panel ni contesta" : "sin certificado, solo por el túnel", msg);
	return 0;
}

static int arg_dias(int argc, char **argv, int *dias, int *compatible)
{
	int i;
	for (i = 0; i < argc; i++) {
		if (!strncmp(argv[i], "dias=", 5) && strspn(argv[i] + 5, "0123456789") == strlen(argv[i] + 5) && argv[i][5] && strlen(argv[i] + 5) < 5)
			*dias = atoi(argv[i] + 5);
		else if (compatible && !strcmp(argv[i], "compatible"))
			*compatible = 1;
		else {
			printf("PANEL: no sé qué es «%.40s» (vale «dias=N»%s).\n", argv[i], compatible ? " y «compatible»" : "");
			return -1;
		}
	}
	return 0;
}

int cliente_consola(int argc, char **argv)
{
	const char *o = argc >= 1 ? argv[0] : "estado";
	char err[4200], s[72];
	es_consola = 1;
	umask(077);
	mkdir(p_dir_panel(), 0700);
	if (!strcmp(o, "estado"))
		return c_estado();
	if (!strcmp(o, "ca"))
		return c_ca();
	if (!strcmp(o, "lista"))
		return c_lista();
	if (!strcmp(o, "modo") && argc == 2)
		return c_modo(argv[1]);
	if (!strcmp(o, "cerrojo-prueba") && argc == 2) {
		/* (para las pruebas y para ver si algo la tiene tomada) la autoridad,
		 * ocupada N segundos: otra orden a la vez espera */
		int n = atoi(argv[1]);
		if (n < 1 || n > 60 || !hay_ca()) {
			printf("PANEL: «cliente cerrojo-prueba N», con N de 1 a 60 (y con la autoridad hecha).\n");
			return 1;
		}
		if (cierra_ca(err, sizeof err) < 0) {
			printf("PANEL: %s.\n", err);
			return 1;
		}
		printf("PANEL: la autoridad, ocupada %d s (prueba del cerrojo).\n", n);
		fflush(stdout);
		sleep((unsigned)n);
		abre_ca();
		printf("PANEL: la autoridad, libre.\n");
		return 0;
	}
	if (!strcmp(o, "crl")) {
		if (!hay_ca()) {
			printf("PANEL: aún no está la autoridad de los clientes.\n");
			return 1;
		}
		if (crl_haz(err, sizeof err) < 0) {
			printf("PANEL: %s\n", err);
			return 1;
		}
		recarga_si_hace_falta("la lista de revocados, hecha otra vez");
		printf("PANEL: la lista de revocados, hecha otra vez (vale %d días).\n", CLI_CRL_DIAS);
		return 0;
	}
	if (!strcmp(o, "nuevo") && (argc >= 3 || argc == 2)) {
		int dias = CLI_DIAS, compat = 0;
		const char *ap = argc >= 3 && strncmp(argv[2], "dias=", 5) && strcmp(argv[2], "compatible") ? argv[2] : "navegador";
		int desde = ap == argv[2] ? 3 : 2;
		if (arg_dias(argc - desde, argv + desde, &dias, &compat) < 0)
			return 2;
		return emite(argv[1], ap, dias, compat, s, sizeof s) ? 1 : 0;
	}
	if ((!strcmp(o, "quita") || !strcmp(o, "revoca")) && argc == 2) {
		struct emitido *e = elige(argv[1]);
		char cn[60], se[72];
		if (!e) {
			printf("PANEL: no hay ningún certificado «%.80s» («ADMIN PANEL cliente lista»).\n", argv[1]);
			return 1;
		}
		if (e->estado == 'R') {
			printf("PANEL: ese certificado ya estaba revocado.\n");
			return 0;
		}
		snprintf(cn, sizeof cn, "%s.%s", e->cuenta, e->aparato);
		copia(se, e->serie, sizeof se);
		if (revoca(e, "cessationOfOperation", err, sizeof err) < 0) {
			printf("PANEL: no se puede: %s\n", err);
			return 1;
		}
		recarga_si_hace_falta("un certificado revocado");
		p_apunta("consola: mTLS: el certificado de cliente «%s» (serie %s), revocado", cn, se);
		printf("PANEL: el certificado «%s» (serie %s), revocado: ya no entra (las sesiones abiertas con él se cierran solas en un segundo).\n", cn, se);
		return 0;
	}
	if (!strcmp(o, "renueva") && argc >= 2) {
		struct emitido *e = elige(argv[1]);
		char cu[24], ap[24], viejo[72];
		int dias = CLI_DIAS, compat = 0;
		if (!e || e->estado == 'R') {
			printf("PANEL: no hay ningún certificado «%.80s» sin revocar («ADMIN PANEL cliente lista»).\n", argv[1]);
			return 1;
		}
		if (arg_dias(argc - 2, argv + 2, &dias, &compat) < 0)
			return 2;
		copia(cu, e->cuenta, sizeof cu);
		copia(ap, e->aparato, sizeof ap);
		copia(viejo, e->serie, sizeof viejo);
		if (emite(cu, ap, dias, compat, s, sizeof s) != 0)
			return 1;
		idx_lee(1);
		e = busca_serie(viejo);
		if (!e || revoca(e, "superseded", err, sizeof err) < 0) {
			printf("PANEL: el nuevo está hecho, pero el de antes (serie %s) no se ha podido revocar: %s\n", viejo, e ? err : "no está");
			return 1;
		}
		recarga_si_hace_falta("un certificado renovado (el de antes, revocado)");
		p_apunta("consola: mTLS: el certificado de cliente «%s.%s», renovado (serie %s; la de antes, %s, revocada)", cu, ap, s, viejo);
		printf("PANEL: el de antes (serie %s), revocado: en ese navegador, quita el viejo e instala el nuevo.\n", viejo);
		return 0;
	}
	printf("ADMIN PANEL cliente: entrar al panel con certificado de cliente (mTLS), además de la contraseña y el 2FA.\n"
	       "  ADMIN PANEL cliente estado                  cómo está (lo de por omisión)\n"
	       "  ADMIN PANEL cliente ca                      hacer la autoridad de este equipo (una vez)\n"
	       "  ADMIN PANEL cliente nuevo CUENTA [APARATO] [dias=N] [compatible]\n"
	       "                                              un certificado para entrar como CUENTA desde ese aparato\n"
	       "                                              (un .p12 en la casa de la cuenta, con una clave que sale una vez;\n"
	       "                                              %d días por omisión, %d como mucho; «compatible»: iPhone y Mac viejos)\n"
	       "  ADMIN PANEL cliente lista                   los emitidos (nombre, serie, hasta cuándo, si vale)\n"
	       "  ADMIN PANEL cliente quita SERIE|CUENTA.APARATO   revocarlo (ya no entra)\n"
	       "  ADMIN PANEL cliente cerrojo-prueba N             ocupar la autoridad N s (pruebas: otra orden a la vez espera)\n"
	       "  ADMIN PANEL cliente renueva SERIE|CUENTA.APARATO [dias=N] [compatible]   uno nuevo, y el de antes revocado\n"
	       "  ADMIN PANEL cliente modo apagado|exigido|fuera   apagado (como antes), exigido (sin él, nada),\n"
	       "                                              fuera (EN PRUEBAS: exigido salvo por el túnel; solo con «PANEL desde tunel»)\n"
	       "  ADMIN PANEL cliente crl                     la lista de revocados otra vez (se renueva sola)\n"
	       "Si te quedas fuera: por SSH o en la consola, «ADMIN PANEL cliente modo apagado».\n",
	       CLI_DIAS, CLI_DIAS_MAX);
	return strcmp(o, "ayuda") ? 2 : 0;
}
