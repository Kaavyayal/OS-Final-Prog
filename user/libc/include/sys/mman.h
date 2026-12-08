/* Copyright (C) 2026 Ahmed Gheith and contributors.
 *
 * Use restricted to classroom projects.
 *
 * THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
 * WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
 * MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY
 * SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
 * WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION
 * OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN
 * CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
 */

#pragma once

#include <stddef.h>

typedef long off_t;

// Linux's values
#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define PROT_EXEC 4

#define MAP_SHARED 0x01
#define MAP_PRIVATE 0x02
#define MAP_FIXED 0x10
#define MAP_ANONYMOUS 0x20

#define MAP_FAILED ((void *)-1)

// The kernel's subset (kernel/vmm.h): PROT_READ | PROT_WRITE (optionally
// | PROT_EXEC), MAP_PRIVATE | MAP_ANONYMOUS (optionally | MAP_FIXED), and
// no files yet (fd is ignored, pass -1). Returns MAP_FAILED if it fails,
// errno says why: EBADF for anything but MAP_ANONYMOUS, EINVAL otherwise.
void *mmap(void *addr, size_t length, int prot, int flags, int fd,
           off_t offset);

// Unmaps the pages in [addr, addr + length). Returns 0, or -1 with errno
// EINVAL for a bad range (unaligned, empty, outside user memory). Like on
// Linux, a range with nothing mapped in it is fine.
int munmap(void *addr, size_t length);
