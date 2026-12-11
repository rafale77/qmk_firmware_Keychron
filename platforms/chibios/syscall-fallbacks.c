/* Copyright 2021 Nick Brassel, QMK
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/types.h>

/* To compile the ChibiOS syscall stubs with picolibc
 * the _reent struct has to be defined. */
#if defined(USE_PICOLIBC)
#    include <stdint.h>
#    if __has_include(<picotls.h>)
#        include <picotls.h>
#    endif
struct _reent;
struct timeval;

#    if defined(__arm__) && defined(__THREAD_LOCAL_STORAGE)
#        include <picotls.h>

/* ChibiOS startup does not set up thread-local storage; initialize the
 * TLS block from picolibc.ld before other constructors run. */
extern char __tls_space[];

__attribute__((constructor(101))) static void picolibc_tls_init(void) {
    _init_tls(__tls_space);
    _set_tls(__tls_space);
}
#    endif
#endif

#pragma GCC diagnostic ignored "-Wmissing-prototypes"

__attribute__((weak, used)) int _open_r(struct _reent *r, const char *path, int flag, int m) {
    __errno_r(r) = ENOENT;
    return -1;
}

__attribute__((weak, used)) int _lseek_r(struct _reent *r, int file, int ptr, int dir) {
    __errno_r(r) = EBADF;
    return -1;
}

__attribute__((weak, used)) int _read_r(struct _reent *r, int file, char *ptr, int len) {
    __errno_r(r) = EBADF;
    return -1;
}

__attribute__((weak, used)) int _write_r(struct _reent *r, int file, char *ptr, int len) {
    __errno_r(r) = EBADF;
    return -1;
}

__attribute__((weak, used)) int _close_r(struct _reent *r, int file) {
    __errno_r(r) = EBADF;
    return -1;
}

__attribute__((weak, used)) int _link_r(struct _reent *r, const char *oldpath, const char *newpath) {
    __errno_r(r) = EPERM;
    return -1;
}

__attribute__((weak, used)) int _unlink_r(struct _reent *r, const char *path) {
    __errno_r(r) = EPERM;
    return -1;
}

__attribute__((weak, used)) clock_t _times_r(struct _reent *r, void *t) {
    __errno_r(r) = EFAULT;
    return -1;
}

__attribute__((weak, used)) int _fstat_r(struct _reent *r, int file, struct stat *st) {
    __errno_r(r) = EBADF;
    return -1;
}

__attribute__((weak, used)) int _isatty_r(struct _reent *r, int fd) {
    __errno_r(r) = EBADF;
    return 0;
}

__attribute__((weak, used)) caddr_t _sbrk_r(struct _reent *r, int incr) {
    __errno_r(r) = ENOMEM;
    return (caddr_t)-1;
}

__attribute__((weak, used)) int _kill(int pid, int sig) {
    errno = EPERM;
    return -1;
}

__attribute__((weak, used)) pid_t _getpid(void) {
    return 1;
}

__attribute__((weak, used)) void _fini(void) {
    return;
}

__attribute__((weak, used, noreturn)) void _exit(int i) {
    while (1)
        ;
}

__attribute__((weak, used)) int _gettimeofday_r(struct _reent *r, struct timeval *t, void *tzp) {
    __errno_r(r) = EPERM;
    return -1;
}

__attribute__((weak, used)) void *__dso_handle;

__attribute__((weak, used)) void __cxa_pure_virtual(void) {
    while (1)
        ;
}

#pragma GCC diagnostic pop

/* newlib's rand() (used by RGB matrix effects) asserts if its state allocation fails,
   and newlib's __assert_func prints the message with fiprintf, which drags several KB
   of stdio/printf code into every image. Same outcome (abort) without the message.
   Weak, so a keyboard or library can still provide its own. */
__attribute__((weak, noreturn)) void __assert_func(const char *file, int line, const char *func, const char *expr) {
    (void)file;
    (void)line;
    (void)func;
    (void)expr;
    abort();
}

/* newlib's abort() raises SIGABRT, which pulls in its signal handling (raise,
   signal, __sigtramp) although nothing here can catch the signal. Halt the system
   the way ChibiOS does on a fatal error instead. Weak, so a keyboard or library can
   still provide its own. */
void chSysHalt(const char *reason);

__attribute__((weak, noreturn)) void abort(void) {
    chSysHalt("abort");
    while (1) {
    }
}

/* newlib-nano's rand() allocates its state with malloc on first use and asserts if
   that fails, which keeps malloc, the heap code, __assert_func and abort in every
   image (~1 KB on Cortex-M0). Picolibc's keeps its state in thread-local storage.
   QMK only uses rand() for lighting and sound effects, so a small xorshift32
   generator does. Weak, so a keyboard or library can still provide its own. */
static uint32_t qmk_rand_state = 2463534242UL;

__attribute__((weak)) void srand(unsigned int seed) {
    qmk_rand_state = seed ? seed : 2463534242UL; // xorshift state must not be 0
}

__attribute__((weak)) int rand(void) {
    uint32_t x = qmk_rand_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    qmk_rand_state = x;
    return (int)(x & RAND_MAX);
}
