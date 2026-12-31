// zig 0.13 calls the stat family of glibc 2.13 with a version number that ARM
// refuses (EINVAL), so OpenSSL cannot open /dev/urandom. These take its place.
#define _GNU_SOURCE
#include <sys/stat.h>
enum { ARM_STAT_VERSION = 3 };
int __xstat(int,const char *,struct stat *);
int __lxstat(int,const char *,struct stat *);
int __fxstat(int,int,struct stat *);
int __xstat64(int,const char *,struct stat64 *);
int __lxstat64(int,const char *,struct stat64 *);
int __fxstat64(int,int,struct stat64 *);
int stat(const char *p,struct stat *s) { return __xstat(ARM_STAT_VERSION,p,s); }
int lstat(const char *p,struct stat *s) { return __lxstat(ARM_STAT_VERSION,p,s); }
int fstat(int f,struct stat *s) { return __fxstat(ARM_STAT_VERSION,f,s); }
int stat64(const char *p,struct stat64 *s) { return __xstat64(ARM_STAT_VERSION,p,s); }
int lstat64(const char *p,struct stat64 *s) { return __lxstat64(ARM_STAT_VERSION,p,s); }
int fstat64(int f,struct stat64 *s) { return __fxstat64(ARM_STAT_VERSION,f,s); }
