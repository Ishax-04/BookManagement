#pragma once
// Budget: an overall spending limit plus optional per-category purchase quotas.
//
// A quota caps how many units (copies/seats), how much money, and optionally how
// many different titles may be bought in one category. Categories with no quota
// are limited only by the total budget.

#include <iosfwd>
#include <map>
#include <optional>
#include <string>

#include "bookmgmt/Money.h"
#include "bookmgmt/Resource.h"

namespace bookmgmt {

struct Quota {
    int maxUnits;                                // maximum copies/seats that may be bought
    Money maxSpend;                              // maximum money that may be spent
    std::optional<int> maxTitles = std::nullopt;  // maximum different titles; none = no limit
};

struct Usage {
    int units = 0;
    Money spent;
    int titles = 0;  // number of different titles bought
};

class Budget {
public:
    explicit Budget(Money total);

    Money total() const { return total_; }
    Money spent() const { return spent_; }
    Money remaining() const { return total_ - spent_; }

    void setQuota(ResourceCategory c, Quota q);
    void removeQuota(ResourceCategory c);
    std::optional<Quota> quotaFor(ResourceCategory c) const;
    Usage usageFor(ResourceCategory c) const;

    // Remaining allowance in a category; nullopt means "no quota set"
    // (or, for titles, "no title limit set").
    std::optional<int> unitsRemaining(ResourceCategory c) const;
    std::optional<Money> spendRemaining(ResourceCategory c) const;
    std::optional<int> titlesRemaining(ResourceCategory c) const;

    // Returns an empty string if the purchase fits, otherwise the reason it
    // does not. Does not change state. The checks run in this order: unit
    // quota, spend quota, title quota, overall budget.
    // `titleId` identifies the title being bought; buying more of a title that
    // was already bought does not use up the title quota. If it is empty the
    // title is unknown and the title quota is not applied.
    std::string check(ResourceCategory c, int units, Money cost,
                      const std::string& titleId = {}) const;

    // Records a purchase. Throws QuotaExceededError / BudgetExceededError
    // (and changes nothing) if it would not fit.
    void commit(ResourceCategory c, int units, Money cost,
                const std::string& titleId = {});

    // Undoes a purchase: gives back the units and money (and the title, once
    // none of its units remain). Throws std::invalid_argument, changing nothing,
    // if more is refunded than was spent in the category.
    void refund(ResourceCategory c, int units, Money cost,
                const std::string& titleId = {});            
    void print(std::ostream& os) const;

    // Q10: year-end rollover. A new budget for next year: quotas are copied,
    // usage starts at zero, and the total is `allocation` (default: this year's
    // total) plus carryPercent% of what is unspent. carryPercent must be 0..100.
    Budget nextYear(int carryPercent,
                    std::optional<Money> allocation = std::nullopt) const;

    // Warning text if the category is past 80% of its unit or spend quota
    // (empty if not, or if the category has no quota).
    std::string warningFor(ResourceCategory c) const;
private:
    enum class Failure { None, BadInput, Quota, Overall };
    Failure evaluate(ResourceCategory c, int units, Money cost,
                     const std::string& titleId, std::string& why) const;
    bool isNewTitle(ResourceCategory c, const std::string& titleId) const;

    Money total_;
    Money spent_;
    std::map<ResourceCategory, Quota> quotas_;
    std::map<ResourceCategory, Usage> usage_;
    std::map<ResourceCategory, std::map<std::string, int>> titles_;  // units held per title id
};

}  // namespace bookmgmt
