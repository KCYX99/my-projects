#ifndef __LINUX_COMPILER_GCC11_H
#define __LINUX_COMPILER_GCC11_H

/*
 * Compatibility header for building U-Boot v2015.07 with GCC 11.x.
 * Copy this file to:
 *   <u-boot-src>/include/linux/compiler-gcc11.h
 */

#ifndef __used
#define __used __attribute__((__used__))
#endif

#ifndef __must_check
#define __must_check __attribute__((warn_unused_result))
#endif

#endif /* __LINUX_COMPILER_GCC11_H */
