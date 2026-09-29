// Counter-Strike.app launcher.
//
// The game ships read-only inside the bundle (Contents/Resources/game). On first run, and whenever the
// bundle version changes, it is synced into ~/Library/Application Support/Counter-Strike using APFS clones
// (no extra disk space), so configs, saves and bot data are written there and never into the bundle.
// The engine is then loaded in-process, so the Dock shows this app's name and icon.

#include <CoreFoundation/CoreFoundation.h>
#include <copyfile.h>
#include <dlfcn.h>
#include <fts.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

typedef void (*pfnChangeGame)(const char *progname);
typedef int (*pfnInit)(int argc, char **argv, const char *progname, int bChangeGame, pfnChangeGame func);
typedef void (*pfnShutdown)(void);

// files the player changes in game: kept as they are when the bundle is updated
static const char *kKeep[] = { "config.cfg", "video.cfg", "opengl.cfg", "ufobot.cfg", NULL };

static int fail(const char *what, const char *detail) {
   CFStringRef msg = CFStringCreateWithFormat(NULL, NULL, CFSTR("%s\n\n%s"), what, detail ? detail : "");
   CFUserNotificationDisplayAlert(0, kCFUserNotificationStopAlertLevel, NULL, NULL, NULL,
      CFSTR("Counter-Strike açılamadı"), msg, NULL, NULL, NULL, NULL);
   CFRelease(msg);
   return 1;
}

static int isKept(const char *path) {
   const char *base = strrchr(path, '/');
   base = base ? base + 1 : path;

   for (int i = 0; kKeep[i]; ++i) {
      if (!strcmp(base, kKeep[i])) {
         return 1;
      }
   }
   return 0;
}

static int readFile(const char *path, char *buf, size_t size) {
   FILE *f = fopen(path, "r");
   size_t n = 0;

   if (f) {
      n = fread(buf, 1, size - 1, f);
      fclose(f);
   }
   buf[n] = '\0';
   return (int)n;
}

// mirror src into dst: directories created, files cloned over (except kept ones that already exist)
static int syncTree(const char *src, const char *dst) {
   char *roots[] = { (char *)src, NULL };
   FTS *fts = fts_open(roots, FTS_PHYSICAL | FTS_NOCHDIR, NULL);
   size_t skip = strlen(src);
   char out[PATH_MAX];
   struct stat st;
   FTSENT *e;
   int err = 0;

   if (!fts) {
      return -1;
   }
   while ((e = fts_read(fts)) != NULL) {
      snprintf(out, sizeof(out), "%s%s", dst, e->fts_path + skip);

      switch (e->fts_info) {
      case FTS_D:
         mkdir(out, 0755);
         break;

      case FTS_F:
      case FTS_SL:
      case FTS_SLNONE:
         if (!strcmp(e->fts_name, ".version") || (isKept(out) && lstat(out, &st) == 0)) {
            break; // .version is written last, so an interrupted sync is redone on the next start
         }
         unlink(out);

         if (copyfile(e->fts_path, out, NULL, COPYFILE_CLONE | COPYFILE_NOFOLLOW) != 0) {
            err = -1;
         }
         removexattr(out, "com.apple.quarantine", XATTR_NOFOLLOW);
         break;
      }
   }
   fts_close(fts);
   return err;
}

int main(int argc, char **argv) {
   char exe[PATH_MAX], real[PATH_MAX], src[PATH_MAX], dst[PATH_MAX], path[PATH_MAX];
   char have[256], want[256];
   uint32_t size = sizeof(exe);

   if (_NSGetExecutablePath(exe, &size) != 0 || !realpath(exe, real)) {
      return fail("Uygulama konumu bulunamadı.", NULL);
   }
   *strrchr(real, '/') = '\0'; // Contents/MacOS
   snprintf(src, sizeof(src), "%s/../Resources/game", real);

   const char *home = getenv("HOME");
   snprintf(dst, sizeof(dst), "%s/Library/Application Support/Counter-Strike", home ? home : "/tmp");
   mkdir(dst, 0755);

   snprintf(path, sizeof(path), "%s/.version", src);
   readFile(path, want, sizeof(want));
   snprintf(path, sizeof(path), "%s/.version", dst);
   readFile(path, have, sizeof(have));

   if (!*want || strcmp(have, want) != 0) {
      char from[PATH_MAX];
      snprintf(from, sizeof(from), "%s/.version", src);

      if (syncTree(src, dst) != 0 || copyfile(from, path, NULL, COPYFILE_DATA) != 0) {
         return fail("Oyun dosyaları hazırlanamadı.", dst);
      }
   }

   setenv("XASH3D_BASEDIR", dst, 1);

   if (chdir(dst) != 0) {
      return fail("Oyun klasörüne geçilemedi.", dst);
   }
   snprintf(path, sizeof(path), "%s/libxash.dylib", dst);
   void *engine = dlopen(path, RTLD_NOW | RTLD_LOCAL);

   if (!engine) {
      return fail("Oyun motoru yüklenemedi.", dlerror());
   }
   pfnInit hostMain = (pfnInit)dlsym(engine, "Host_Main");
   pfnShutdown hostShutdown = (pfnShutdown)dlsym(engine, "Host_Shutdown");

   if (!hostMain) {
      return fail("Oyun motoru bozuk.", dlerror());
   }
   int ret = hostMain(argc, argv, "cstrike", 0, NULL);

   if (hostShutdown) {
      hostShutdown();
   }
   return ret;
}
