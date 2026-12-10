#pragma once

// Public key of the catalog's signed manifest (see README.md, "Mises a jour
// transparentes"). Written by scripts/make_connect_manifest_key.sh from the
// private key whose PEM goes into the site's CONNECT_MANIFEST_KEY.
//
// Empty = no key embedded (development build): transparent updates are off,
// the installers are used without the SHA-256 check, and GK_CONNECT_MANIFEST_PUBKEY
// (modulus in hex) may provide a key for local tests. A release must embed it.

namespace gkc
{
inline constexpr const char* manifestModulusHex = "";
inline constexpr const char* manifestExponentHex = "10001";
} // namespace gkc
