/*
 * string.c - Simple string utilities implementation
 */

#include "string.h"
#include <stdarg.h>
#include <stdint.h>

// Simple implementation of strlen
size_t strlen(const char* str) {
    size_t len = 0;
    while (str[len])
        len++;
    return len;
}

// Simple implementation of strncmp
int strncmp(const char* s1, const char* s2, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (s1[i] != s2[i]) {
            return (unsigned char)s1[i] - (unsigned char)s2[i];
        }
        if (s1[i] == '\0') {
            return 0;
        }
    }
    return 0;
}

// Simple implementation of strncpy
char* strncpy(char* dest, const char* src, size_t n) {
    size_t i;
    for (i = 0; i < n && src[i] != '\0'; i++) {
        dest[i] = src[i];
    }
    for (; i < n; i++) {
        dest[i] = '\0';
    }
    return dest;
}

// Simple implementation of memset
void* memset(void* s, int c, size_t n) {
    unsigned char* p = (unsigned char*)s;
    
    for (size_t i = 0; i < n; i++) {
        p[i] = (unsigned char)c;
    }
    
    return s;
}

// Simple implementation of memcpy
void* memcpy(void* dest, const void* src, size_t n) {
    unsigned char* d = (unsigned char*)dest;
    const unsigned char* s = (const unsigned char*)src;
    
    for (size_t i = 0; i < n; i++) {
        d[i] = s[i];
    }
    
    return dest;
}

// Simple implementation of memcmp
int memcmp(const void* s1, const void* s2, size_t n) {
    const unsigned char* a = (const unsigned char*)s1;
    const unsigned char* b = (const unsigned char*)s2;
    for (size_t i = 0; i < n; i++) {
        if (a[i] != b[i]) return (int)a[i] - (int)b[i];
    }
    return 0;
}

// Simple implementation of strcmp
int strcmp(const char* s1, const char* s2) {
    while (*s1 && (*s1 == *s2)) {
        s1++; s2++;
    }
    return (unsigned char)*s1 - (unsigned char)*s2;
}

// Helpers for snprintf
static void append_char(char* dst, size_t size, size_t* off, char c) {
    if (*off + 1 < size) {
        dst[*off] = c;
    }
    (*off)++;
}

static void append_str(char* dst, size_t size, size_t* off, const char* s) {
    for (size_t i = 0; s[i] != '\0'; i++) {
        append_char(dst, size, off, s[i]);
    }
}

// Divide *v by a small base (2..16) in place and return the remainder.
// Works on 16-bit chunks so it only needs 32-bit division: the kernel is
// built for i386 without libgcc, so a plain 64-bit '/' or '%' would emit an
// unresolved call to __udivdi3/__umoddi3.
static unsigned divmod_u64(uint64_t* v, unsigned base) {
    uint64_t q = 0;
    uint32_t r = 0;
    for (int shift = 48; shift >= 0; shift -= 16) {
        uint32_t cur = (r << 16) | (uint32_t)((*v >> shift) & 0xFFFFu);
        q |= (uint64_t)(cur / base) << shift;
        r = cur % base;
    }
    *v = q;
    return r;
}

// Format flags parsed from a conversion specification.
#define FMT_LEFT 0x1  // '-': left-justify within the field width
#define FMT_ZERO 0x2  // '0': pad numbers with leading zeros
#define FMT_PLUS 0x4  // '+': always print a sign for signed conversions
#define FMT_SPACE 0x8 // ' ': print a space in place of a '+' sign

static void append_padding(char* dst, size_t size, size_t* off, char c, int n) {
    while (n-- > 0) {
        append_char(dst, size, off, c);
    }
}

// Emit an already-converted field honoring width and the '-' flag.
static void append_field(char* dst, size_t size, size_t* off, const char* s,
                         size_t len, int width, int flags) {
    int pad = width > (int)len ? width - (int)len : 0;
    if (!(flags & FMT_LEFT)) append_padding(dst, size, off, ' ', pad);
    for (size_t i = 0; i < len; i++) append_char(dst, size, off, s[i]);
    if (flags & FMT_LEFT) append_padding(dst, size, off, ' ', pad);
}

// Emit an integer: optional sign/prefix, then digits, honoring width,
// precision (minimum digit count) and the '-' / '0' flags like C99 printf.
static void append_number(char* dst, size_t size, size_t* off, uint64_t v,
                          unsigned base, int is_upper, char sign,
                          const char* prefix, int width, int precision,
                          int flags) {
    char buf[24];  // 2^64-1 needs 20 decimal or 16 hex digits
    const char* digits = is_upper ? "0123456789ABCDEF" : "0123456789abcdef";
    int n = 0;
    if (v == 0 && precision != 0) {
        buf[n++] = '0';
    }
    while (v != 0) {
        buf[n++] = digits[divmod_u64(&v, base)];
    }

    int zeros = precision > n ? precision - n : 0;
    int prefix_len = (sign ? 1 : 0) + (int)strlen(prefix);
    int total = prefix_len + zeros + n;
    int pad = width > total ? width - total : 0;

    // The '0' flag is ignored when '-' is given or a precision is specified.
    if ((flags & FMT_ZERO) && !(flags & FMT_LEFT) && precision < 0) {
        zeros += pad;
        pad = 0;
    }

    if (!(flags & FMT_LEFT)) append_padding(dst, size, off, ' ', pad);
    if (sign) append_char(dst, size, off, sign);
    append_str(dst, size, off, prefix);
    append_padding(dst, size, off, '0', zeros);
    while (n--) append_char(dst, size, off, buf[n]);
    if (flags & FMT_LEFT) append_padding(dst, size, off, ' ', pad);
}

// Length modifiers understood by vsnprintf.
enum fmt_length {
    LEN_DEFAULT,
    LEN_HH,
    LEN_H,
    LEN_L,
    LEN_LL,
    LEN_Z,
};

// Minimal C99-style vsnprintf for the freestanding kernel.
// Supported: flags '-', '0', '+', ' ', '#'; field width and precision
// (decimal or '*'); length modifiers hh, h, l, ll, z, j, t; conversions
// d i u x X o p c s %. Unsupported conversions are copied through literally.
int vsnprintf(char* str, size_t size, const char* format, va_list ap) {
    size_t off = 0;
    for (size_t i = 0; format[i] != '\0'; i++) {
        if (format[i] != '%') {
            append_char(str, size, &off, format[i]);
            continue;
        }
        size_t spec_start = i;
        i++;

        // Flags
        int flags = 0;
        int alt = 0;
        for (;; i++) {
            if (format[i] == '-') flags |= FMT_LEFT;
            else if (format[i] == '0') flags |= FMT_ZERO;
            else if (format[i] == '+') flags |= FMT_PLUS;
            else if (format[i] == ' ') flags |= FMT_SPACE;
            else if (format[i] == '#') alt = 1;
            else break;
        }

        // Field width
        int width = 0;
        if (format[i] == '*') {
            width = va_arg(ap, int);
            if (width < 0) {
                flags |= FMT_LEFT;
                width = -width;
            }
            i++;
        } else {
            while (format[i] >= '0' && format[i] <= '9') {
                width = width * 10 + (format[i] - '0');
                i++;
            }
        }

        // Precision (-1 means "not specified")
        int precision = -1;
        if (format[i] == '.') {
            i++;
            precision = 0;
            if (format[i] == '*') {
                precision = va_arg(ap, int);
                if (precision < 0) precision = -1;
                i++;
            } else {
                while (format[i] >= '0' && format[i] <= '9') {
                    precision = precision * 10 + (format[i] - '0');
                    i++;
                }
            }
        }

        // Length modifier
        enum fmt_length len = LEN_DEFAULT;
        if (format[i] == 'h') {
            len = LEN_H;
            i++;
            if (format[i] == 'h') { len = LEN_HH; i++; }
        } else if (format[i] == 'l') {
            len = LEN_L;
            i++;
            if (format[i] == 'l') { len = LEN_LL; i++; }
        } else if (format[i] == 'z' || format[i] == 't') {
            len = LEN_Z;
            i++;
        } else if (format[i] == 'j') {
            len = LEN_LL;
            i++;
        }

        char conv = format[i];
        switch (conv) {
        case 'd':
        case 'i': {
            int64_t v;
            if (len == LEN_LL) v = va_arg(ap, long long);
            else if (len == LEN_L) v = va_arg(ap, long);
            else if (len == LEN_Z) v = (int64_t)va_arg(ap, ptrdiff_t);
            else v = va_arg(ap, int);
            if (len == LEN_H) v = (short)v;
            else if (len == LEN_HH) v = (signed char)v;

            char sign = 0;
            uint64_t mag;
            if (v < 0) {
                sign = '-';
                mag = (uint64_t)0 - (uint64_t)v;  // well-defined for INT64_MIN
            } else {
                if (flags & FMT_PLUS) sign = '+';
                else if (flags & FMT_SPACE) sign = ' ';
                mag = (uint64_t)v;
            }
            append_number(str, size, &off, mag, 10, 0, sign, "", width, precision, flags);
            break;
        }
        case 'u':
        case 'x':
        case 'X':
        case 'o': {
            uint64_t v;
            if (len == LEN_LL) v = va_arg(ap, unsigned long long);
            else if (len == LEN_L) v = va_arg(ap, unsigned long);
            else if (len == LEN_Z) v = va_arg(ap, size_t);
            else v = va_arg(ap, unsigned int);
            if (len == LEN_H) v = (unsigned short)v;
            else if (len == LEN_HH) v = (unsigned char)v;

            unsigned base = conv == 'u' ? 10 : (conv == 'o' ? 8 : 16);
            const char* prefix = "";
            if (alt && v != 0) {
                if (conv == 'x') prefix = "0x";
                else if (conv == 'X') prefix = "0X";
                else if (conv == 'o') prefix = "0";
            }
            append_number(str, size, &off, v, base, conv == 'X', 0, prefix, width, precision, flags);
            break;
        }
        case 'p': {
            uint64_t v = (uint64_t)(uintptr_t)va_arg(ap, void*);
            append_number(str, size, &off, v, 16, 0, 0, "0x", width, precision, flags);
            break;
        }
        case 'c': {
            char c = (char)va_arg(ap, int);
            append_field(str, size, &off, &c, 1, width, flags);
            break;
        }
        case 's': {
            const char* s = va_arg(ap, const char*);
            if (!s) s = "(null)";
            size_t slen = 0;
            while (s[slen] != '\0' && (precision < 0 || slen < (size_t)precision)) {
                slen++;
            }
            append_field(str, size, &off, s, slen, width, flags);
            break;
        }
        case '%':
            append_char(str, size, &off, '%');
            break;
        default:
            // Unsupported specifier: copy it through literally for visibility.
            for (size_t k = spec_start; k <= i && format[k] != '\0'; k++) {
                append_char(str, size, &off, format[k]);
            }
            if (format[i] == '\0') i--;  // let the loop see the terminator
            break;
        }
    }
    // Null-terminate if space
    if (size > 0) {
        size_t term = off < size ? off : size - 1;
        str[term] = '\0';
    }
    return (int)off;
}

int snprintf(char* str, size_t size, const char* format, ...) {
    va_list ap;
    va_start(ap, format);
    int n = vsnprintf(str, size, format, ap);
    va_end(ap);
    return n;
}
