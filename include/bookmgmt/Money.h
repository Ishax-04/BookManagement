#pragma once
// Money: fixed-point amount stored in minor units (e.g. paise/cents), together
// with a 3-letter currency code (INR unless another one is given).
// Using an integer avoids floating-point rounding errors in cost/budget sums.
//
// Adding, subtracting or comparing two amounts in different currencies throws
// CurrencyMismatchError. There is no conversion between currencies.

#include <cstdint>
#include <iosfwd>
#include <string>

namespace bookmgmt {

namespace detail {
// Packs a 3-letter currency code into one number (one byte per letter), so
// Money stays small and its comparisons stay constexpr.
constexpr std::uint32_t packCurrency(char a, char b, char c) {
    return (static_cast<std::uint32_t>(static_cast<unsigned char>(a)) << 16) |
           (static_cast<std::uint32_t>(static_cast<unsigned char>(b)) << 8) |
           static_cast<std::uint32_t>(static_cast<unsigned char>(c));
}
inline constexpr std::uint32_t kDefaultCurrency = packCurrency('I', 'N', 'R');
}  // namespace detail

class Money {
public:
    constexpr Money() = default;  // zero, in the default currency (INR)

    // Construct from minor units: Money::fromMinor(12550) == 125.50 (INR)
    static constexpr Money fromMinor(std::int64_t minor) {
        return Money(minor, detail::kDefaultCurrency);
    }
    // The same in another currency: Money::fromMinor(1250, "USD") == 12.50 USD
    static Money fromMinor(std::int64_t minor, const std::string& currency);
    // Construct from major + minor parts: Money::of(125, 50) == 125.50 (INR)
    static Money of(std::int64_t major, int minor = 0);
    // The same in another currency: Money::of(12, 50, "USD")
    static Money of(std::int64_t major, int minor, const std::string& currency);

    constexpr std::int64_t minorUnits() const { return minor_; }
    double toDouble() const { return static_cast<double>(minor_) / 100.0; }
    // "1234.50" / "-3.05"; a currency other than INR is added: "12.50 USD".
    std::string toString() const;

    // The 3-letter currency code, e.g. "INR".
    std::string currency() const;
    constexpr bool sameCurrency(Money o) const { return code_ == o.code_; }

    // This amount times num/den, rounded half away from zero (den must be > 0).
    // The result is in the same currency.
    Money scaled(std::int64_t num, std::int64_t den) const;

    constexpr bool isZero() const { return minor_ == 0; }
    constexpr bool isNegative() const { return minor_ < 0; }

    // Adding or subtracting amounts in different currencies throws
    // CurrencyMismatchError (and changes nothing).
    Money& operator+=(Money o) { requireSame(o); minor_ += o.minor_; return *this; }
    Money& operator-=(Money o) { requireSame(o); minor_ -= o.minor_; return *this; }
    Money& operator*=(std::int64_t k) { minor_ *= k; return *this; }

    friend Money operator+(Money a, Money b) { return a += b; }
    friend Money operator-(Money a, Money b) { return a -= b; }
    friend Money operator*(Money a, std::int64_t k) { return a *= k; }
    friend Money operator*(std::int64_t k, Money a) { return a *= k; }

    // Comparing amounts in different currencies also throws CurrencyMismatchError.
    friend constexpr bool operator==(Money a, Money b) { a.requireSame(b); return a.minor_ == b.minor_; }
    friend constexpr bool operator!=(Money a, Money b) { a.requireSame(b); return a.minor_ != b.minor_; }
    friend constexpr bool operator<(Money a, Money b) { a.requireSame(b); return a.minor_ < b.minor_; }
    friend constexpr bool operator<=(Money a, Money b) { a.requireSame(b); return a.minor_ <= b.minor_; }
    friend constexpr bool operator>(Money a, Money b) { a.requireSame(b); return a.minor_ > b.minor_; }
    friend constexpr bool operator>=(Money a, Money b) { a.requireSame(b); return a.minor_ >= b.minor_; }

private:
    explicit constexpr Money(std::int64_t minor, std::uint32_t code)
        : minor_(minor), code_(code) {}

    constexpr void requireSame(Money o) const {
        if (code_ != o.code_) throwMismatch(*this, o);
    }
    [[noreturn]] static void throwMismatch(Money a, Money b);

    std::int64_t minor_ = 0;
    std::uint32_t code_ = detail::kDefaultCurrency;
};

std::ostream& operator<<(std::ostream& os, Money m);

}  // namespace bookmgmt