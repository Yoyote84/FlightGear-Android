#ifndef ANDROID_EGL_SURFACE_H
#define ANDROID_EGL_SURFACE_H

#include <android/native_window.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Cree un contexte EGL / OpenGL ES 3.0 lie a la surface Android.
 * Appel depuis le thread UI lorsque la SurfaceView est creee.
 */
void fg_android_surface_created(ANativeWindow* window);

/**
 * Notifie un changement de taille de surface (rotation, pliage/depliage).
 */
void fg_android_surface_changed(int width, int height);

/**
 * Detruit le contexte EGL et relache la surface.
 * Appel quand la SurfaceView est detruite.
 */
void fg_android_surface_destroyed();

#ifdef __cplusplus
}
#endif

#endif // ANDROID_EGL_SURFACE_H
