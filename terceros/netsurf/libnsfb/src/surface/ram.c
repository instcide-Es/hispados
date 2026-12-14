/*
 * Copyright 2009 Vincent Sanders <vince@simtec.co.uk>
 *
 * This file is part of libnsfb, http://www.netsurf-browser.org/
 * Licenced under the MIT License,
 *                http://www.opensource.org/licenses/mit-license.php
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "libnsfb.h"
#include "libnsfb_plot.h"
#include "libnsfb_event.h"

#include "nsfb.h"
#include "surface.h"
#include "plot.h"
#include <stdint.h>

/* (Hispa, AUDITORÍA 0.8.28, NV1) lo más que mide una superficie en memoria */
#define RAM_TOPE ((uint64_t)256 * 1024 * 1024)

#define UNUSED(x) ((x) = (x))

static int ram_defaults(nsfb_t *nsfb)
{
    nsfb->width = 0;
    nsfb->height = 0;
    nsfb->format = NSFB_FMT_ABGR8888;

    /* select default sw plotters for bpp */
    select_plotters(nsfb);

    return 0;
}


static int ram_initialise(nsfb_t *nsfb)
{
    size_t size;
    uint8_t *fbptr;

    /* (Hispa, AUDITORÍA 0.8.28, NV1) la cuenta en 64 bits y con tope: en int
     * de 32 daba la vuelta y se reservaba de menos */
    /* (0.8.29) por debajo del tope (con 256 MB justos, la cuenta en int de
     * los BITS ya daba la vuelta), y el tamaño contado en 64 bits */
    if (nsfb->width <= 0 || nsfb->height <= 0 || (uint64_t)nsfb->width * (uint64_t)nsfb->height * (uint64_t)nsfb->bpp / 8 >= RAM_TOPE) {
        return -1;
    }
    size = (size_t)((uint64_t)nsfb->width * (uint64_t)nsfb->height * (uint64_t)nsfb->bpp / 8);
    fbptr = realloc(nsfb->ptr, size);
    if (fbptr == NULL) {
        return -1;
    }

    nsfb->ptr = fbptr;
    nsfb->linelen = (nsfb->width * nsfb->bpp) / 8;

    return 0;
}

static int
ram_set_geometry(nsfb_t *nsfb, int width, int height, enum nsfb_format_e format)
{
    size_t startsize; /* (Hispa, 0.8.29) en size_t, de la cuenta en 64 bits */
    size_t endsize;

    int prev_width;
    int prev_height;
    enum nsfb_format_e prev_format;

    prev_width = nsfb->width;
    prev_height = nsfb->height;
    prev_format = nsfb->format;

    startsize = (size_t)((uint64_t)nsfb->width * (uint64_t)nsfb->height * (uint64_t)nsfb->bpp / 8);

    if (width > 0) {
	nsfb->width = width;
    }

    if (height > 0) {
	nsfb->height = height;
    }

    if (format != NSFB_FMT_ANY) {
	nsfb->format = format;
    }

    /* select soft plotters appropriate for format */
    select_plotters(nsfb);

    /* (Hispa, AUDITORÍA 0.8.28, NV1) en 64 bits y con tope: si no, como si
     * no se pudiera reservar (todo como estaba) */
    if ((uint64_t)nsfb->width * (uint64_t)nsfb->height * (uint64_t)nsfb->bpp / 8 >= RAM_TOPE) {
        nsfb->width = prev_width;
        nsfb->height = prev_height;
        nsfb->format = prev_format;
        select_plotters(nsfb);
        return -1;
    }

    /* reallocate surface memory if necessary */
    endsize = (size_t)((uint64_t)nsfb->width * (uint64_t)nsfb->height * (uint64_t)nsfb->bpp / 8);
    if ((nsfb->ptr != NULL) && (startsize != endsize)) {
        uint8_t *fbptr;
        fbptr = realloc(nsfb->ptr, endsize);
        if (fbptr == NULL) {
            /* allocation failed so put everything back as it was */
            nsfb->width = prev_width;
            nsfb->height = prev_height;
            nsfb->format = prev_format;
            select_plotters(nsfb);

            return -1;
        }
        nsfb->ptr = fbptr;
    }

    nsfb->linelen = (nsfb->width * nsfb->bpp) / 8;

    return 0;
}


static int ram_finalise(nsfb_t *nsfb)
{
    free(nsfb->ptr);

    return 0;
}

static bool ram_input(nsfb_t *nsfb, nsfb_event_t *event, int timeout)
{
    UNUSED(nsfb);
    UNUSED(event);
    UNUSED(timeout);
    return false;
}

const nsfb_surface_rtns_t ram_rtns = {
    .defaults = ram_defaults,
    .initialise = ram_initialise,
    .finalise = ram_finalise,
    .input = ram_input,
    .geometry = ram_set_geometry,
};

NSFB_SURFACE_DEF(ram, NSFB_SURFACE_RAM, &ram_rtns)

/*
 * Local variables:
 *  c-basic-offset: 4
 *  tab-width: 8
 * End:
 */
