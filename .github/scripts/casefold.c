#define _GNU_SOURCE

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *fold_root;

static void ensure_root(void) {
	if (!fold_root)
		fold_root = getenv("S2CX_CASEFOLD_ROOT");
}

static int under_root(const char *path) {
	size_t n;

	ensure_root();
	if (!path || !fold_root || !fold_root[0])
		return 0;
	if (path[0] != '/')
		return 1;
	n = strlen(fold_root);
	return strncmp(path, fold_root, n) == 0 && (path[n] == '\0' || path[n] == '/');
}

static void ascii_lower(char *text) {
	for (; *text; text++) {
		if (*text >= 'A' && *text <= 'Z')
			*text = (char)(*text - 'A' + 'a');
	}
}

static const char *fold_path(const char *path, char *buf, size_t buf_size) {
	if (!under_root(path) || strlen(path) >= buf_size)
		return path;
	memcpy(buf, path, strlen(path) + 1);
	ascii_lower(buf);
	return buf;
}

int open(const char *path, int flags, ...) {
	static int (*real_open)(const char *, int, ...);
	char folded[PATH_MAX];
	mode_t mode = 0;

	if (!real_open)
		real_open = dlsym(RTLD_NEXT, "open");
	if (flags & O_CREAT) {
		va_list args;
		va_start(args, flags);
		mode = (mode_t)va_arg(args, int);
		va_end(args);
		return real_open(fold_path(path, folded, sizeof folded), flags, mode);
	}
	return real_open(fold_path(path, folded, sizeof folded), flags);
}

int open64(const char *path, int flags, ...) {
	static int (*real_open64)(const char *, int, ...);
	char folded[PATH_MAX];
	mode_t mode = 0;

	if (!real_open64)
		real_open64 = dlsym(RTLD_NEXT, "open64");
	if (flags & O_CREAT) {
		va_list args;
		va_start(args, flags);
		mode = (mode_t)va_arg(args, int);
		va_end(args);
		return real_open64(fold_path(path, folded, sizeof folded), flags, mode);
	}
	return real_open64(fold_path(path, folded, sizeof folded), flags);
}

int openat(int dirfd, const char *path, int flags, ...) {
	static int (*real_openat)(int, const char *, int, ...);
	char folded[PATH_MAX];
	mode_t mode = 0;

	if (!real_openat)
		real_openat = dlsym(RTLD_NEXT, "openat");
	if (flags & O_CREAT) {
		va_list args;
		va_start(args, flags);
		mode = (mode_t)va_arg(args, int);
		va_end(args);
		return real_openat(dirfd, fold_path(path, folded, sizeof folded), flags, mode);
	}
	return real_openat(dirfd, fold_path(path, folded, sizeof folded), flags);
}

FILE *fopen(const char *path, const char *mode) {
	static FILE *(*real_fopen)(const char *, const char *);
	char folded[PATH_MAX];

	if (!real_fopen)
		real_fopen = dlsym(RTLD_NEXT, "fopen");
	return real_fopen(fold_path(path, folded, sizeof folded), mode);
}

FILE *fopen64(const char *path, const char *mode) {
	static FILE *(*real_fopen64)(const char *, const char *);
	char folded[PATH_MAX];

	if (!real_fopen64)
		real_fopen64 = dlsym(RTLD_NEXT, "fopen64");
	return real_fopen64(fold_path(path, folded, sizeof folded), mode);
}

int access(const char *path, int mode) {
	static int (*real_access)(const char *, int);
	char folded[PATH_MAX];

	if (!real_access)
		real_access = dlsym(RTLD_NEXT, "access");
	return real_access(fold_path(path, folded, sizeof folded), mode);
}

int stat(const char *path, struct stat *buf) {
	static int (*real_stat)(const char *, struct stat *);
	char folded[PATH_MAX];

	if (!real_stat)
		real_stat = dlsym(RTLD_NEXT, "stat");
	return real_stat(fold_path(path, folded, sizeof folded), buf);
}

int lstat(const char *path, struct stat *buf) {
	static int (*real_lstat)(const char *, struct stat *);
	char folded[PATH_MAX];

	if (!real_lstat)
		real_lstat = dlsym(RTLD_NEXT, "lstat");
	return real_lstat(fold_path(path, folded, sizeof folded), buf);
}
