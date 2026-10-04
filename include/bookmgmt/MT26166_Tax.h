// MT26166 Ishwaani Batra

#pragma once
// TaxPolicy: configurable tax rates for print and electronic resources.
// Rates are stored in basis points (1/100 of a percent): 500 = 5.00%, 1850 = 18.50%.
// The default policy has both rates at zero, so nothing is taxed until you set it.

#include <stdexcept>

#include "bookmgmt/Money.h"
#include "bookmgmt/Resource.h"

namespace bookmgmt {

class TaxPolicy {
public:
    TaxPolicy() = default;
    TaxPolicy(int printRateBp, int electronicRateBp) {
        setPrintRateBp(printRateBp);
        setElectronicRateBp(electronicRateBp);
    }

    int printRateBp() const { return printBp_; }
    int electronicRateBp() const { return electronicBp_; }

    void setPrintRateBp(int bp) { printBp_ = checked(bp); }
    void setElectronicRateBp(int bp) { electronicBp_ = checked(bp); }

    // Tax due on a pre-tax amount for this resource (electronic or print rate).
    Money taxOn(const Resource& r, Money preTax) const {
        return preTax.scaled(r.isDigital() ? electronicBp_ : printBp_, 10000);
    }

private:
    static int checked(int bp) {
        if (bp < 0) throw std::invalid_argument("tax rate must not be negative");
        return bp;
    }
    int printBp_ = 0;
    int electronicBp_ = 0;
};

}  // namespace bookmgmt
