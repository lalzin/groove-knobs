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
inline constexpr const char* manifestModulusHex = "ccbdac8de9a29d9873d7d99dcfc5de8c8433f473a67b1fb7acd4c3f464c78b87d039ed8728e71f7c8f0588d421ea4b8cf4a95883f1706961386455b1e91534ad1c69099352c512240e40e495adfc71bffc5abbdfe4ed3982da762886f8af3b063c11efa4e14f2b0dd4954647e8907b5163591a914b8f9015f659e6d9265ebdf358c7f4ae30a0e1420b7bf5c4eb63b6b363068df40c6139a96979922f1898b97576b99331c2517100b37ab2279691df6b5d92f0adac8e8240fa5c4f0fb6579f668f77acead10e9f30bad31e11ee6f5094083616647ef72f1d14a0f8f122e815a4e78bed5474eed751befb0c8604080ef61285c5b344905b0716a2215da468fc9399a024ddda44daf07d252b5c1fc52207f78d63eaf7f0027213b3e9455dd162c8475ae6eb081321502d2a2072ef165c0ee95bad04b0d25f0e8d6e8772bf6b694fd679f4f7bdeec4c4b7ab42b85bd01a477b039e3d98e48fab905c0e929fb9238400705ff139304b4612a7aa67dde735d2aa1a7709178bf78f0cd58832777bb7db";
inline constexpr const char* manifestExponentHex = "10001";
} // namespace gkc
