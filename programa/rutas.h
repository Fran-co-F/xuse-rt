/* rutas.h - archivos en un sistema POSIX que distingue mayusculas, y donde esta el juego. Lo usa android.c; en Linux solo se prueba. */
#pragma once
#include <stdbool.h>
#include <stddef.h>

bool ruta_real(const char *ruta, char *o, size_t n);             /* la misma, con las mayusculas que tenga en el disco; false si no esta */
bool ruta_juego(const char *ruta, char *o, size_t n);            /* la carpeta del juego (la que tiene HD/CDFiles) desde ruta o alguna de las de arriba */
bool ruta_de_uri(const char *uri, char *o, size_t n);            /* del selector de archivos de Android (content://...) a una ruta; false si no tiene */
bool ruta_fuente_ja(const char *fonts_xml, char *o, size_t n);   /* la primera fuente en japones de /system/etc/fonts.xml, sin carpeta */
