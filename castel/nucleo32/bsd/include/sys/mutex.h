/* sys/mutex.h - (CAPA-BSD) los candados. El servicio es de un solo hilo y
 * las «interrupciones» se atienden por sondeo desde ese mismo hilo: tomar
 * un candado solo cuenta (para avisar si alguno se queda tomado).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#ifndef _HISPA_BSD_SYS_MUTEX_H_
#define _HISPA_BSD_SYS_MUTEX_H_
struct mutex { int mtx_tomado; int mtx_ipl; };
#define MUTEX_INITIALIZER(ipl) { 0, (ipl) }
#define mtx_init(m, ipl) do { (m)->mtx_tomado = 0; (m)->mtx_ipl = (ipl); } while (0)
void mtx_enter(struct mutex *);
void mtx_leave(struct mutex *);
int mtx_enter_try(struct mutex *);
#define MUTEX_ASSERT_LOCKED(m) do { } while (0)
#define MUTEX_ASSERT_UNLOCKED(m) do { } while (0)
#endif
