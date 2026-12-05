/* MinGW-w64 before version 12 lacks the BCrypt algorithm pseudo-handles that
 * Wine's ncrypt uses. Values as in the Windows SDK and newer MinGW-w64. */
#include_next <bcrypt.h>

#ifndef NCFIX_BCRYPT_COMPAT
#define NCFIX_BCRYPT_COMPAT
#ifndef BCRYPT_RSA_ALG_HANDLE
#define BCRYPT_RSA_ALG_HANDLE ((BCRYPT_ALG_HANDLE) 0x000000e1)
#endif
#ifndef BCRYPT_ECDSA_P256_ALG_HANDLE
#define BCRYPT_ECDSA_P256_ALG_HANDLE ((BCRYPT_ALG_HANDLE) 0x000002e1)
#endif
#ifndef BCRYPT_ECDSA_P384_ALG_HANDLE
#define BCRYPT_ECDSA_P384_ALG_HANDLE ((BCRYPT_ALG_HANDLE) 0x000002f1)
#endif
#ifndef BCRYPT_ECDSA_P521_ALG_HANDLE
#define BCRYPT_ECDSA_P521_ALG_HANDLE ((BCRYPT_ALG_HANDLE) 0x00000301)
#endif
#endif
