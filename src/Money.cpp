#include "bookmgmt/Money.h"

#include <cctype>
#include <ostream>
#include <stdexcept>

#include "bookmgmt/Exceptions.h"

namespace bookmgmt {

namespace {
// "usd" or "USD" -> the packed code. Anything but exactly three letters is rejected.
std::uint32_t parseCurrency(const std::string& code) {
    if (code.size() != 3)
        throw std::invalid_argument("currency code must be 3 letters: '" + code + "'");
    char upper[3];
    for (std::size_t i = 0; i < 3; ++i) {
        const unsigned char ch = static_cast<unsigned char>(code[i]);
        if (!std::isalpha(ch))
            throw std::invalid_argument("currency code must be 3 letters: '" + code + "'");
        upper[i] = static_cast<char>(std::toupper(ch));
    }
    return detail::packCurrency(upper[0], upper[1], upper[2]);
}

std::int64_t minorFromParts(std::int64_t major, int minor) {
    if (minor < 0 || minor > 99)
        throw std::invalid_argument("minor part must be in 0..99");
    const std::int64_t sign = major < 0 ? -1 : 1;
    return major * 100 + sign * minor;
}
}  // namespace

Money Money::fromMinor(std::int64_t minor, const std::string& currency) {
    return Money(minor, parseCurrency(currency));
}

Money Money::of(std::int64_t major, int minor) {
    return Money(minorFromParts(major, minor), detail::kDefaultCurrency);
}

Money Money::of(std::int64_t major, int minor, const std::string& currency) {
    const std::int64_t minorUnits = minorFromParts(major, minor);
    return Money(minorUnits, parseCurrency(currency));
}

std::string Money::currency() const {
    return std::string{static_cast<char>((code_ >> 16) & 0xFF),
                       static_cast<char>((code_ >> 8) & 0xFF),
                       static_cast<char>(code_ & 0xFF)};
}

void Money::throwMismatch(Money a, Money b) {
    throw CurrencyMismatchError("cannot mix currencies: " + a.currency() + " and " +
                                b.currency());
}

Money Money::scaled(std::int64_t num, std::int64_t den) const {
    if (den <= 0) throw std::invalid_argument("denominator must be positive");
    const std::int64_t n = minor_ * num;
    const std::int64_t half = den / 2;
    return Money(n >= 0 ? (n + half) / den : -((-n + half) / den), code_);
}

std::string Money::toString() const {
    const std::int64_t absMinor = minor_ < 0 ? -minor_ : minor_;
    std::string s = std::to_string(absMinor / 100);
    const auto frac = absMinor % 100;
    s += '.';
    if (frac < 10) s += '0';
    s += std::to_string(frac);
    if (minor_ < 0) s = "-" + s;
    if (code_ != detail::kDefaultCurrency) s += " " + currency();
    return s;
}

std::ostream& operator<<(std::ostream& os, Money m) { return os << m.toString(); }

}  // namespace bookmgmt