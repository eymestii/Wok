#include "ui_estilo.h"

#include <gtk/gtk.h>

static const char *CSS =
    "window { background-color: #222325; color: #ededed; }\n"
    ".banner { background-color: #222325; padding: 8px 12px; }\n"
    ".titulo { font-size: 14px; color: #f2f2f2; }\n"
    ".titulo-seccion { font-size: 12px; color: #dcdcdc; }\n"
    ".panel { background-color: #222325; }\n"
    ".dim { color: #a6a8ab; }\n"
    "button { background-image: none; background-color: #38393c; color: #f2f2f2;"
    "padding: 6px 12px; border-radius: 0px; }\n"
    "button:hover { background-color: #45464a; }\n"
    "button.sugerido { background-color: #55575c; color: #ffffff; }\n"
    "button.sugerido:hover { background-color: #626469; }\n"
    "button:disabled { opacity: 0.45; }\n"
    "entry, spinbutton { background-image: none; background-color: #2b2c2f;"
    "color: #f2f2f2; border-radius: 0px; }\n"
    "spinbutton button { border: none; }\n"
    "list { background-color: #222325; color: #ededed; }\n"
    "listboxrow { padding: 4px 6px; }\n"
    "listboxrow:selected { background-color: #46474b; color: #ffffff; }\n"
    "scale trough { background-color: rgba(0, 0, 0, 0.35); border-radius: 0px;"
    "min-height: 8px; }\n"
    "scale highlight { background-color: rgba(255, 255, 255, 0.75); }\n"
    "scale slider { background: none; background-color: transparent;"
    "border: none; box-shadow: none; opacity: 0;"
    "min-width: 0; min-height: 0; padding: 0; margin: 0; }\n"
    "progressbar trough { background-image: none; background-color: #333437; border-radius: 0px; }\n"
    "progressbar progress { background-color: #222325; }\n";

void ui_aplicar_estilo(void) {
    GtkCssProvider *provider = gtk_css_provider_new();
    gtk_css_provider_load_from_string(provider, CSS);
    gtk_style_context_add_provider_for_display(
        gdk_display_get_default(),
        GTK_STYLE_PROVIDER(provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);
}
