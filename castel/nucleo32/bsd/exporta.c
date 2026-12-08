/* exporta.c - (CAPA-BSD) los nombres del «núcleo de BSD» que ve un módulo de
 * controlador (.HBD): la tabla con la que modulo.c resuelve lo que el
 * módulo deja sin definir. Un nombre que no esté aquí no existe para los
 * módulos: si uno lo pide, no se carga y se dice cuál falta. Añadir un
 * nombre no rompe los módulos de antes; quitarlo o cambiarle los
 * argumentos sí (entonces sube HBD_ABI, hispa/modulo.h).
 * Copyright (C) 2026 Carlos Sanz y contribuidores. GPL-2.0 o posterior. */
#include <stddef.h>
int strcmp(const char *, const char *);
void *bsd_exportado(const char *nombre);

extern void bsd_printf(void);
extern void bsd_snprintf(void);
extern void bsd_vsnprintf(void);
extern void bsd_panic(void);
extern void bsd_log(void);
extern void bsd_strlcpy(void);
extern void bsd_strlcat(void);
extern void bsd_strncmp(void);
extern void bsd_malloc(void);
extern void bsd_mallocarray(void);
extern void bsd_free(void);
extern void bsd_delay(void);
extern void bsd_tsleep(void);
extern void bsd_tsleep_nsec(void);
extern void bsd_wakeup(void);
extern void bsd_microuptime(void);
extern void bsd_getmicrouptime(void);
extern void bsd_mtx_enter(void);
extern void bsd_mtx_enter_try(void);
extern void bsd_mtx_leave(void);
extern void bsd_timeout_set(void);
extern void bsd_timeout_del(void);
extern void bsd_timeout_add(void);
extern void bsd_timeout_add_sec(void);
extern void bsd_timeout_add_msec(void);
extern void bsd_timeout_add_usec(void);
extern void bsd_timeout_add_nsec(void);
extern void bsd_config_found_sm(void);
extern void bsd_config_activate_children(void);
extern void bsd_config_detach(void);
extern void bsd_config_defer(void);
extern void bsd_pci_conf_read(void);
extern void bsd_pci_conf_write(void);
extern void bsd_pci_make_tag(void);
extern void bsd_pci_decompose_tag(void);
extern void bsd_pci_mapreg_info(void);
extern void bsd_pci_mapreg_type(void);
extern void bsd_pci_mapreg_probe(void);
extern void bsd_pci_mapreg_map(void);
extern void bsd_pci_get_capability(void);
extern void bsd_pci_matchbyid(void);
extern void bsd_pci_set_powerstate(void);
extern void bsd_pci_intr_map(void);
extern void bsd_pci_intr_map_msi(void);
extern void bsd_pci_intr_string(void);
extern void bsd_pci_intr_establish(void);
extern void bsd_pci_intr_disestablish(void);
extern void bsd_bus_space_map(void);
extern void bsd_bus_space_unmap(void);
extern void bsd_bus_space_subregion(void);
extern void bsd_bus_space_vaddr(void);
extern void bsd_bus_space_read_1(void);
extern void bsd_bus_space_read_2(void);
extern void bsd_bus_space_read_4(void);
extern void bsd_bus_space_write_1(void);
extern void bsd_bus_space_write_2(void);
extern void bsd_bus_space_write_4(void);
extern void bsd_bus_space_read_multi_1(void);
extern void bsd_bus_space_read_multi_2(void);
extern void bsd_bus_space_read_multi_4(void);
extern void bsd_bus_space_write_multi_1(void);
extern void bsd_bus_space_write_multi_2(void);
extern void bsd_bus_space_write_multi_4(void);
extern void bsd_bus_space_read_region_1(void);
extern void bsd_bus_space_read_region_4(void);
extern void bsd_bus_space_write_region_1(void);
extern void bsd_bus_space_write_region_4(void);
extern void bsd_bus_dmamem_alloc(void);
extern void bsd_bus_dmamem_free(void);
extern void bsd_bus_dmamem_map(void);
extern void bsd_bus_dmamem_unmap(void);
extern void bsd_bus_dmamap_create(void);
extern void bsd_bus_dmamap_destroy(void);
extern void bsd_bus_dmamap_load(void);
extern void bsd_bus_dmamap_load_raw(void);
extern void bsd_bus_dmamap_unload(void);
extern void bsd_bus_dmamap_sync(void);
extern void bsd_audio_attach_mi(void);
extern void bsd_audioprint(void);
extern void bsd_loadfirmware(void);
extern char bsd_hz[];
extern char bsd_ticks[];
extern char bsd_cold[];
extern char bsd_audio_lock[];
extern void memcpy(void);
extern void memmove(void);
extern void memset(void);
extern void memcmp(void);
extern void strlen(void);
extern void __udivdi3(void);
extern void __umoddi3(void);
extern void __divdi3(void);
extern void __moddi3(void);
extern void __udivmoddi4(void);

static const struct { const char *nombre; void *donde; } tabla[] = {
	{"printf", (void *)bsd_printf},
	{"snprintf", (void *)bsd_snprintf},
	{"vsnprintf", (void *)bsd_vsnprintf},
	{"panic", (void *)bsd_panic},
	{"log", (void *)bsd_log},
	{"strlcpy", (void *)bsd_strlcpy},
	{"strlcat", (void *)bsd_strlcat},
	{"strncmp", (void *)bsd_strncmp},
	{"malloc", (void *)bsd_malloc},
	{"mallocarray", (void *)bsd_mallocarray},
	{"free", (void *)bsd_free},
	{"delay", (void *)bsd_delay},
	{"tsleep", (void *)bsd_tsleep},
	{"tsleep_nsec", (void *)bsd_tsleep_nsec},
	{"wakeup", (void *)bsd_wakeup},
	{"microuptime", (void *)bsd_microuptime},
	{"getmicrouptime", (void *)bsd_getmicrouptime},
	{"mtx_enter", (void *)bsd_mtx_enter},
	{"mtx_enter_try", (void *)bsd_mtx_enter_try},
	{"mtx_leave", (void *)bsd_mtx_leave},
	{"timeout_set", (void *)bsd_timeout_set},
	{"timeout_del", (void *)bsd_timeout_del},
	{"timeout_add", (void *)bsd_timeout_add},
	{"timeout_add_sec", (void *)bsd_timeout_add_sec},
	{"timeout_add_msec", (void *)bsd_timeout_add_msec},
	{"timeout_add_usec", (void *)bsd_timeout_add_usec},
	{"timeout_add_nsec", (void *)bsd_timeout_add_nsec},
	{"config_found_sm", (void *)bsd_config_found_sm},
	{"config_activate_children", (void *)bsd_config_activate_children},
	{"config_detach", (void *)bsd_config_detach},
	{"config_defer", (void *)bsd_config_defer},
	{"pci_conf_read", (void *)bsd_pci_conf_read},
	{"pci_conf_write", (void *)bsd_pci_conf_write},
	{"pci_make_tag", (void *)bsd_pci_make_tag},
	{"pci_decompose_tag", (void *)bsd_pci_decompose_tag},
	{"pci_mapreg_info", (void *)bsd_pci_mapreg_info},
	{"pci_mapreg_type", (void *)bsd_pci_mapreg_type},
	{"pci_mapreg_probe", (void *)bsd_pci_mapreg_probe},
	{"pci_mapreg_map", (void *)bsd_pci_mapreg_map},
	{"pci_get_capability", (void *)bsd_pci_get_capability},
	{"pci_matchbyid", (void *)bsd_pci_matchbyid},
	{"pci_set_powerstate", (void *)bsd_pci_set_powerstate},
	{"pci_intr_map", (void *)bsd_pci_intr_map},
	{"pci_intr_map_msi", (void *)bsd_pci_intr_map_msi},
	{"pci_intr_string", (void *)bsd_pci_intr_string},
	{"pci_intr_establish", (void *)bsd_pci_intr_establish},
	{"pci_intr_disestablish", (void *)bsd_pci_intr_disestablish},
	{"bus_space_map", (void *)bsd_bus_space_map},
	{"bus_space_unmap", (void *)bsd_bus_space_unmap},
	{"bus_space_subregion", (void *)bsd_bus_space_subregion},
	{"bus_space_vaddr", (void *)bsd_bus_space_vaddr},
	{"bus_space_read_1", (void *)bsd_bus_space_read_1},
	{"bus_space_read_2", (void *)bsd_bus_space_read_2},
	{"bus_space_read_4", (void *)bsd_bus_space_read_4},
	{"bus_space_write_1", (void *)bsd_bus_space_write_1},
	{"bus_space_write_2", (void *)bsd_bus_space_write_2},
	{"bus_space_write_4", (void *)bsd_bus_space_write_4},
	{"bus_space_read_multi_1", (void *)bsd_bus_space_read_multi_1},
	{"bus_space_read_multi_2", (void *)bsd_bus_space_read_multi_2},
	{"bus_space_read_multi_4", (void *)bsd_bus_space_read_multi_4},
	{"bus_space_write_multi_1", (void *)bsd_bus_space_write_multi_1},
	{"bus_space_write_multi_2", (void *)bsd_bus_space_write_multi_2},
	{"bus_space_write_multi_4", (void *)bsd_bus_space_write_multi_4},
	{"bus_space_read_region_1", (void *)bsd_bus_space_read_region_1},
	{"bus_space_read_region_4", (void *)bsd_bus_space_read_region_4},
	{"bus_space_write_region_1", (void *)bsd_bus_space_write_region_1},
	{"bus_space_write_region_4", (void *)bsd_bus_space_write_region_4},
	{"bus_dmamem_alloc", (void *)bsd_bus_dmamem_alloc},
	{"bus_dmamem_free", (void *)bsd_bus_dmamem_free},
	{"bus_dmamem_map", (void *)bsd_bus_dmamem_map},
	{"bus_dmamem_unmap", (void *)bsd_bus_dmamem_unmap},
	{"bus_dmamap_create", (void *)bsd_bus_dmamap_create},
	{"bus_dmamap_destroy", (void *)bsd_bus_dmamap_destroy},
	{"bus_dmamap_load", (void *)bsd_bus_dmamap_load},
	{"bus_dmamap_load_raw", (void *)bsd_bus_dmamap_load_raw},
	{"bus_dmamap_unload", (void *)bsd_bus_dmamap_unload},
	{"bus_dmamap_sync", (void *)bsd_bus_dmamap_sync},
	{"audio_attach_mi", (void *)bsd_audio_attach_mi},
	{"audioprint", (void *)bsd_audioprint},
	{"loadfirmware", (void *)bsd_loadfirmware},
	{"hz", (void *)bsd_hz},
	{"ticks", (void *)bsd_ticks},
	{"cold", (void *)bsd_cold},
	{"audio_lock", (void *)bsd_audio_lock},
	{"memcpy", (void *)memcpy},
	{"memmove", (void *)memmove},
	{"memset", (void *)memset},
	{"memcmp", (void *)memcmp},
	{"strlen", (void *)strlen},
	{"strcmp", (void *)strcmp},
	{"__udivdi3", (void *)__udivdi3},
	{"__umoddi3", (void *)__umoddi3},
	{"__divdi3", (void *)__divdi3},
	{"__moddi3", (void *)__moddi3},
	{"__udivmoddi4", (void *)__udivmoddi4},
};

void *bsd_exportado(const char *nombre)
{
	size_t i;

	for (i = 0; i < sizeof tabla / sizeof tabla[0]; i++)
		if (!strcmp(tabla[i].nombre, nombre))
			return tabla[i].donde;
	return NULL;
}
