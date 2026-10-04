#include "bookmgmt/Budget.h"

#include <iomanip>
#include <ostream>
#include <stdexcept>

#include "bookmgmt/Exceptions.h"

namespace bookmgmt {

namespace {
// Every category, in the order Budget::print() lists them.
const ResourceCategory kAllCategories[] = {ResourceCategory::Book,
                                           ResourceCategory::ElectronicResource,
                                           ResourceCategory::Journal,
                                           ResourceCategory::EBook,
                                           ResourceCategory::AudioBook,
                                           ResourceCategory::Thesis};
}

Budget::Budget(Money total) : total_(total) {
    if (total_.isNegative()) throw std::invalid_argument("budget must not be negative");
}

void Budget::setQuota(ResourceCategory c, Quota q) {
    if (q.maxUnits < 0 || q.maxSpend.isNegative() || (q.maxTitles && *q.maxTitles < 0))
        throw std::invalid_argument("quota limits must not be negative");
    quotas_[c] = q;
}

void Budget::removeQuota(ResourceCategory c) { quotas_.erase(c); }

std::optional<Quota> Budget::quotaFor(ResourceCategory c) const {
    auto it = quotas_.find(c);
    if (it == quotas_.end()) return std::nullopt;
    return it->second;
}

Usage Budget::usageFor(ResourceCategory c) const {
    auto it = usage_.find(c);
    return it == usage_.end() ? Usage{} : it->second;
}

std::optional<int> Budget::unitsRemaining(ResourceCategory c) const {
    auto q = quotaFor(c);
    if (!q) return std::nullopt;
    return q->maxUnits - usageFor(c).units;
}

std::optional<Money> Budget::spendRemaining(ResourceCategory c) const {
    auto q = quotaFor(c);
    if (!q) return std::nullopt;
    return q->maxSpend - usageFor(c).spent;
}

std::optional<int> Budget::titlesRemaining(ResourceCategory c) const {
    auto q = quotaFor(c);
    if (!q || !q->maxTitles) return std::nullopt;
    return *q->maxTitles - usageFor(c).titles;
}

bool Budget::isNewTitle(ResourceCategory c, const std::string& titleId) const {
    if (titleId.empty()) return false;  // unknown title: not counted
    auto it = titles_.find(c);
    return it == titles_.end() || it->second.count(titleId) == 0;
}

Budget::Failure Budget::evaluate(ResourceCategory c, int units, Money cost,
                                 const std::string& titleId, std::string& why) const {
    if (units <= 0) {
        why = "quantity must be positive";
        return Failure::BadInput;
    }
    if (cost.isNegative()) {
        why = "cost must not be negative";
        return Failure::BadInput;
    }
    if (auto left = unitsRemaining(c); left && units > *left) {
        why = std::string(categoryName(c)) + " unit quota exceeded: requested " +
              std::to_string(units) + ", " + std::to_string(*left) + " remaining";
        return Failure::Quota;
    }
    if (auto left = spendRemaining(c); left && cost > *left) {
        why = std::string(categoryName(c)) + " spend quota exceeded: cost " +
              cost.toString() + ", " + left->toString() + " remaining";
        return Failure::Quota;
    }
    if (auto left = titlesRemaining(c); left && isNewTitle(c, titleId) && *left < 1) {
        why = std::string(categoryName(c)) + " title quota exceeded: at most " +
              std::to_string(*quotaFor(c)->maxTitles) + " different titles allowed";
        return Failure::Quota;
    }
    if (cost > remaining()) {
        why = "overall budget exceeded: cost " + cost.toString() + ", " +
              remaining().toString() + " remaining";
        return Failure::Overall;
    }
    why.clear();
    return Failure::None;
}

std::string Budget::check(ResourceCategory c, int units, Money cost,
                          const std::string& titleId) const {
    std::string why;
    evaluate(c, units, cost, titleId, why);
    return why;
}

void Budget::commit(ResourceCategory c, int units, Money cost,
                    const std::string& titleId) {
    std::string why;
    switch (evaluate(c, units, cost, titleId, why)) {
        case Failure::None: break;
        case Failure::BadInput: throw std::invalid_argument(why);
        case Failure::Quota: throw QuotaExceededError(why);
        case Failure::Overall: throw BudgetExceededError(why);
    }
    Usage& u = usage_[c];
    u.units += units;
    u.spent += cost;
    if (!titleId.empty()) {
        int& titleUnits = titles_[c][titleId];
        if (titleUnits == 0) ++u.titles;  // first units of a new title
        titleUnits += units;
    }
    spent_ += cost;
}

void Budget::refund(ResourceCategory c, int units, Money cost,
                    const std::string& titleId) {
    if (units <= 0) throw std::invalid_argument("quantity must be positive");
    if (cost.isNegative()) throw std::invalid_argument("cost must not be negative");
    auto usage = usage_.find(c);
    if (usage == usage_.end() || units > usage->second.units || cost > usage->second.spent)
        throw std::invalid_argument("refund exceeds what was spent in this category");

    usage->second.units -= units;
    usage->second.spent -= cost;
    spent_ -= cost;

    if (titleId.empty()) return;
    auto category = titles_.find(c);
    if (category == titles_.end()) return;
    auto title = category->second.find(titleId);
    if (title == category->second.end()) return;
    title->second -= units;
    if (title->second <= 0) {  // no units of this title left: it stops counting
        category->second.erase(title);
        --usage->second.titles;
    }
}

void Budget::print(std::ostream& os) const {
    os << "Budget: total " << total_ << ", spent " << spent_ << ", remaining "
       << remaining() << "\n";
    os << std::left << std::setw(22) << "  Category" << std::setw(18) << "Units used/max"
       << std::setw(22) << "Spend used/max" << "Titles used/max\n";
    for (ResourceCategory c : kAllCategories) {
        const Usage u = usageFor(c);
        const auto q = quotaFor(c);
        const std::string units =
            std::to_string(u.units) + "/" + (q ? std::to_string(q->maxUnits) : "-");
        const std::string spend =
            u.spent.toString() + "/" + (q ? q->maxSpend.toString() : "-");
        const std::string titles =
            std::to_string(u.titles) + "/" +
            (q && q->maxTitles ? std::to_string(*q->maxTitles) : "-");
        os << "  " << std::setw(20) << categoryName(c) << std::setw(18) << units
           << std::setw(22) << spend << titles << "\n";
    }
}
Budget Budget::nextYear(int carryPercent, std::optional<Money> allocation) const {
    if (carryPercent < 0 || carryPercent > 100)
        throw std::invalid_argument("carry-forward percentage must be between 0 and 100");
    const Money unspent = remaining().isNegative() ? Money() : remaining();
    const Money carried = unspent.scaled(carryPercent, 100);
    Budget next(allocation.value_or(total_) + carried);
    for (ResourceCategory c : kAllCategories)
        if (auto q = quotaFor(c)) next.setQuota(c, *q);
    return next;
}

namespace {
constexpr int kWarnPercent = 80;  // warn once a category is past this share of a quota
}

std::string Budget::warningFor(ResourceCategory c) const {
    const auto q = quotaFor(c);
    if (!q) return {};
    const Usage u = usageFor(c);
    std::string detail;
    if (static_cast<std::int64_t>(u.units) * 100 >
        static_cast<std::int64_t>(q->maxUnits) * kWarnPercent)
        detail = "units " + std::to_string(u.units) + "/" + std::to_string(q->maxUnits);
    if (u.spent.minorUnits() * 100 > q->maxSpend.minorUnits() * kWarnPercent) {
        if (!detail.empty()) detail += ", ";
        detail += "spend " + u.spent.toString() + "/" + q->maxSpend.toString();
    }
    if (detail.empty()) return {};
    return std::string(categoryName(c)) + " is past " + std::to_string(kWarnPercent) +
           "% of its quota (" + detail + ")";
}
}  // namespace bookmgmt
