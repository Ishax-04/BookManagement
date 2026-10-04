#include "bookmgmt/Acquisition.h"

#include <iomanip>
#include <map>
#include <ostream>
#include <stdexcept>

#include "bookmgmt/Exceptions.h"

namespace bookmgmt {

namespace {
// Adds up one Money field over the history: approved purchases count as
// positive, cancellations as negative.
Money sumApproved(const std::vector<PurchaseRecord>& history, Money PurchaseRecord::*field) {
    Money sum;
    for (const auto& rec : history) {
        if (!rec.approved) continue;
        if (rec.isCancellation)
            sum -= rec.*field;
        else
            sum += rec.*field;
    }
    return sum;
}
}  // namespace

AcquisitionManager::AcquisitionManager(Catalog& catalog, Budget& budget)
    : catalog_(catalog), budget_(&budget) {}

AcquisitionManager::AcquisitionManager(Catalog& catalog, DepartmentBudgets& departments)
    : catalog_(catalog), departments_(&departments) {}

Budget* AcquisitionManager::budgetFor(const std::string& department,
                                      std::string& why) const {
    if (department.empty()) {
        if (budget_) return budget_;
        why = "a department is required";
        return nullptr;
    }
    if (departments_ && departments_->has(department)) return &departments_->get(department);
    why = "unknown department: " + department;
    return nullptr;
}

PriceQuote AcquisitionManager::price(const Resource& r, int quantity) const {
    const VendorOffer* offer = vendors_ ? vendors_->cheapest(r.id()) : nullptr;
    const Money pre = offer ? r.costAtUnitPrice(quantity, offer->unitPrice)
                            : r.costFor(quantity);  // may throw invalid_argument
    const Money tax = taxPolicy_.taxOn(r, pre);
    return PriceQuote{pre, tax, pre + tax, offer ? offer->vendor : std::string()};
}

Money AcquisitionManager::quote(const std::string& id, int quantity) const {
    return quoteDetailed(id, quantity).total;
}

PriceQuote AcquisitionManager::quoteDetailed(const std::string& id, int quantity) const {
    return price(catalog_.get(id), quantity);
}

bool AcquisitionManager::canPurchase(const std::string& id, int quantity,
                                     std::string* reason,
                                     const std::string& department) const {
    std::string why;
    std::string departmentWhy;
    Budget* budget = budgetFor(department, departmentWhy);
    if (const Resource* r = catalog_.find(id)) {
        if (quantity <= 0)
            why = "quantity must be positive";
        else if (!budget)
            why = departmentWhy;
        else
            why = budget->check(r->category(), quantity, price(*r, quantity).total, id);
    } else {
        why = "resource not found: " + id;
    }
    if (reason) *reason = why;
    return why.empty();
}

PurchaseRecord& AcquisitionManager::record(const Resource* r, const std::string& id,
                                           int qty, const PriceQuote& q, bool approved,
                                           std::string reason,
                                           const std::string& department) {
    history_.push_back(PurchaseRecord{
        nextOrderNo_++, id, r ? r->title() : std::string("(unknown)"),
        r ? r->category() : ResourceCategory::Book, qty, q.total, approved,
        std::move(reason), q.preTax, q.tax});
    history_.back().department = department;
    history_.back().vendor = q.vendor;
    return history_.back();
}

const PurchaseRecord& AcquisitionManager::purchase(const std::string& id, int quantity,
                                                   const std::string& department) {
    const Resource& r = catalog_.get(id);        // may throw NotFoundError
    std::string why;
    Budget* budget = budgetFor(department, why);
    if (!budget) throw UnknownDepartmentError(why);
    const PriceQuote q = price(r, quantity);     // may throw invalid_argument
    budget->commit(r.category(), quantity, q.total, id);  // may throw quota/budget errors
    catalog_.addHoldings(id, quantity);
    PurchaseRecord& rec = record(&r, id, quantity, q, true, {}, department);
    rec.warning = budget->warningFor(r.category());
    return rec;
}

const PurchaseRecord& AcquisitionManager::cancel(int orderNo) {
    const PurchaseRecord* found = nullptr;
    for (const auto& rec : history_)
        if (rec.orderNo == orderNo) found = &rec;
    if (!found) throw OrderNotFoundError(orderNo);

    const std::string label = "order #" + std::to_string(orderNo);
    if (found->isCancellation || !found->approved)
        throw OrderNotCancellableError(label + " is not an approved purchase");
    if (cancelled_.count(orderNo))
        throw OrderNotCancellableError(label + " has already been cancelled");

    const PurchaseRecord original = *found;  // copy: history_ may reallocate below
    const Resource& r = catalog_.get(original.resourceId);  // may throw NotFoundError
    std::string why;
    Budget* budget = budgetFor(original.department, why);
    if (!budget) throw UnknownDepartmentError(why);
        // Copies or seats that are out cannot be taken out of the holdings.
    if (catalog_.available(original.resourceId) < original.quantity)
        throw OrderNotCancellableError(label + " cannot be cancelled: some of its copies or seats are in use");
    budget->refund(original.category, original.quantity, original.cost, original.resourceId);
    catalog_.addHoldings(original.resourceId, -original.quantity);
    cancelled_.insert(orderNo);

    PurchaseRecord& rec =
        record(&r, original.resourceId, original.quantity,
               PriceQuote{original.preTaxCost, original.tax, original.cost, original.vendor}, true, {},
               original.department);
    rec.isCancellation = true;
    rec.cancelsOrder = orderNo;
    return rec;
}

std::vector<PurchaseRecord> AcquisitionManager::processBatch(
    const std::vector<PurchaseRequest>& reqs, BatchMode mode) {
    std::vector<PurchaseRecord> results;
    results.reserve(reqs.size());

    if (mode == BatchMode::AllOrNothing) {
        // Dry run on copies of the budgets, so nothing real changes unless every
        // request fits. Earlier requests use up quota that later ones would need.
        std::map<std::string, Budget> trial;  // copy of each budget used, by department
        std::vector<std::string> reasons(reqs.size());
        bool anyRejected = false;
        for (std::size_t i = 0; i < reqs.size(); ++i) {
            const PurchaseRequest& req = reqs[i];
            const Resource* r = catalog_.find(req.resourceId);
            std::string departmentWhy;
            Budget* real = budgetFor(req.department, departmentWhy);
            std::string& why = reasons[i];
            if (!r) {
                why = "resource not found: " + req.resourceId;
            } else if (req.quantity <= 0) {
                why = "quantity must be positive";
            } else if (!real) {
                why = departmentWhy;
            } else {
                auto it = trial.find(req.department);
                if (it == trial.end()) it = trial.emplace(req.department, *real).first;
                const PriceQuote q = price(*r, req.quantity);
                why = it->second.check(r->category(), req.quantity, q.total, req.resourceId);
                if (why.empty())
                    it->second.commit(r->category(), req.quantity, q.total, req.resourceId);
            }
            if (!why.empty()) anyRejected = true;
        }
        if (anyRejected) {
            for (std::size_t i = 0; i < reqs.size(); ++i) {
                const PurchaseRequest& req = reqs[i];
                const Resource* r = catalog_.find(req.resourceId);
                PriceQuote q{};
                if (r && req.quantity > 0) q = price(*r, req.quantity);
                const std::string why =
                    reasons[i].empty()
                        ? "not bought: all-or-nothing batch has a rejected request"
                        : reasons[i];
                results.push_back(
                    record(r, req.resourceId, req.quantity, q, false, why, req.department));
            }
            return results;
        }
    }

    for (const auto& req : reqs) {
        const Resource* r = catalog_.find(req.resourceId);
        std::string departmentWhy;
        Budget* budget = budgetFor(req.department, departmentWhy);
        PriceQuote q{};
        std::string why;
        if (!r) {
            why = "resource not found: " + req.resourceId;
        } else if (req.quantity <= 0) {
            why = "quantity must be positive";
        } else if (!budget) {
            why = departmentWhy;
        } else {
            q = price(*r, req.quantity);
            why = budget->check(r->category(), req.quantity, q.total, req.resourceId);
        }

        if (why.empty()) {
            results.push_back(purchase(req.resourceId, req.quantity, req.department));
        } else {
            results.push_back(
                record(r, req.resourceId, req.quantity, q, false, why, req.department));
        }
    }
    return results;
}

Money AcquisitionManager::totalSpent() const {
    return sumApproved(history_, &PurchaseRecord::cost);
}

Money AcquisitionManager::totalPreTax() const {
    return sumApproved(history_, &PurchaseRecord::preTaxCost);
}

Money AcquisitionManager::totalTax() const {
    return sumApproved(history_, &PurchaseRecord::tax);
}

void AcquisitionManager::printReport(std::ostream& os) const {
    os << "Order history (" << history_.size() << " orders)\n";
    for (const auto& rec : history_) {
        os << "  #" << std::setw(3) << std::left << rec.orderNo << " "
           << (rec.isCancellation ? "CANCELED" : rec.approved ? "APPROVED" : "REJECTED")
           << "  " << std::setw(6) << rec.resourceId << " x" << std::setw(3)
           << rec.quantity << " " << std::setw(12) << std::right
           << ((rec.isCancellation ? "-" : "") + rec.cost.toString()) << std::left << "  "
           << rec.title;
        if (!rec.department.empty()) os << "  {" << rec.department << "}";
        if (!rec.vendor.empty()) os << "  (vendor: " << rec.vendor << ")";
        if (rec.isCancellation) os << "  (cancels #" << rec.cancelsOrder << ")";
        if (!rec.tax.isZero())
            os << "  [pre-tax " << rec.preTaxCost << " + tax " << rec.tax << "]";
        if (!rec.approved) os << "\n        reason: " << rec.reason;
        if (!rec.warning.empty()) os << "\n        warning: " << rec.warning;
        os << "\n";
    }
    os << "Total pre-tax:          " << totalPreTax() << "\n";
    os << "Total tax:              " << totalTax() << "\n";
    os << "Total spent (post-tax): " << totalSpent() << "\n";
}

}  // namespace bookmgmt