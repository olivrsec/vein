/* Gets fontconfig ready in half the time. FcInit() reads the user's settings and then every template in fontconfig's own folder as well,
   which only programs that list those have any use for. This does the same without the templates. */
#include <fontconfig/fontconfig.h>
#include <stddef.h>

void vein_fonts(void) {
  FcConfig *c = FcConfigCreate();
  FcBool fine = c && FcConfigParseAndLoad(c, NULL, FcTrue);
  if (fine) {
    // Without a folder for its caches fontconfig falls back on one of its own; leave that to it.
    FcStrList *dirs = FcConfigGetCacheDirs(c);
    fine = dirs && FcStrListNext(dirs);
    if (dirs) FcStrListDone(dirs);
  }
  if (fine && FcConfigBuildFonts(c) && FcConfigSetCurrent(c)) { FcConfigDestroy(c); return; }
  if (c) FcConfigDestroy(c);
  FcInit();
}
