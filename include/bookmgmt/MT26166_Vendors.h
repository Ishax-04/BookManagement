// MT26166 Ishwaani Batra
#pragma once
// VendorList: the vendors that sell each resource, and the price each one asks.

#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "bookmgmt/Money.h"

namespace bookmgmt {

struct VendorOffer {
    std::string vendor;
    Money unitPrice;  // per copy (print) or per seat (electronic)
};

class VendorList {
public:
    // Adds an offer, or updates the price if this vendor already sells the
    // resource. Throws std::invalid_argument for an empty vendor name or a
    // negative price.
    void addOffer(const std::string& resourceId, const std::string& vendor, Money unitPrice) {
        if (vendor.empty()) throw std::invalid_argument("vendor name must not be empty");
        if (unitPrice.isNegative()) throw std::invalid_argument("price must not be negative");
        auto& list = offers_[resourceId];
        for (auto& offer : list) {
            if (offer.vendor == vendor) {
                offer.unitPrice = unitPrice;
                return;
            }
        }
        list.push_back(VendorOffer{vendor, unitPrice});
    }

    bool hasOffers(const std::string& resourceId) const {
        auto it = offers_.find(resourceId);
        return it != offers_.end() && !it->second.empty();
    }

    // All offers for a resource, in the order they were added (empty if none).
    const std::vector<VendorOffer>& offers(const std::string& resourceId) const {
        static const std::vector<VendorOffer> none;
        auto it = offers_.find(resourceId);
        return it == offers_.end() ? none : it->second;
    }

    // The lowest-priced offer (the first one added wins a tie), or nullptr.
    const VendorOffer* cheapest(const std::string& resourceId) const {
        const VendorOffer* best = nullptr;
        for (const auto& offer : offers(resourceId))
            if (!best || offer.unitPrice < best->unitPrice) best = &offer;
        return best;
    }

private:
    std::map<std::string, std::vector<VendorOffer>> offers_;
};

}  // namespace bookmgmt