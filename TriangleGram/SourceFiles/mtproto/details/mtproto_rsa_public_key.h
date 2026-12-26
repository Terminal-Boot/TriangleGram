#pragma once

#include "base/bytes.h"

namespace MTP::details {

class RSAPublicKey final {
public:
	RSAPublicKey() = default;
	RSAPublicKey(bytes::const_span nBytes, bytes::const_span eBytes);
	RSAPublicKey(RSAPublicKey &&other) = default;
	RSAPublicKey(const RSAPublicKey &other) = default;
	RSAPublicKey &operator=(RSAPublicKey &&other) = default;
	RSAPublicKey &operator=(const RSAPublicKey &other) = default;

	explicit RSAPublicKey(bytes::const_span key);

	[[nodiscard]] bool empty() const;
	[[nodiscard]] bool valid() const;
	[[nodiscard]] uint64 fingerprint() const;
	[[nodiscard]] bytes::vector getN() const;
	[[nodiscard]] bytes::vector getE() const;

	[[nodiscard]] bytes::vector encrypt(bytes::const_span data) const;

	[[nodiscard]] bytes::vector decrypt(bytes::const_span data) const;

	[[nodiscard]] bytes::vector encryptOAEPpadding(bytes::const_span data) const;

private:
	class Private;
	std::shared_ptr<Private> _private;

};

}
