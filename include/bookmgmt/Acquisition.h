#pragma once
// AcquisitionManager: turns purchase requests into orders, enforcing the
// Budget's quotas, updating Catalog holdings and keeping an order history.

#include <iosfwd>
#include <string>
#include <vector>

#include "bookmgmt/Budget.h"
#include "bookmgmt/Catalog.h"
#include "bookmgmt/Tax.h"

namespace bookmgmt {

struct PurchaseRequest {
    std::string resourceId;
    int quantity;  // copies for print, seats for electronic
};

struct PurchaseRecord {
    int orderNo;
    std::string resourceId;
    std::string title;
    ResourceCategory category;
    int quantity;
    Money cost;
    bool approved;
    std::string reason;  // why it was rejected; empty if approved
    Money preTaxCost;    // cost before tax
    Money tax;           // tax added (cost == preTaxCost + tax)
};

// Price of a request: what the resource costs, the tax on it, and the total.
struct PriceQuote {
    Money preTax;
    Money tax;
    Money total;
};

class AcquisitionManager {
public:
    AcquisitionManager(Catalog& catalog, Budget& budget);

     // Tax rates (default: no tax). Quotas and the budget are checked against
    // the post-tax cost.
    void setTaxPolicy(const TaxPolicy& policy) { taxPolicy_ = policy; }
    const TaxPolicy& taxPolicy() const { return taxPolicy_; }

    // Total payable for a request, including tax, without buying anything.
    // Throws NotFoundError.
    Money quote(const std::string& id, int quantity) const;
    // Same, split into pre-tax, tax and total.
    PriceQuote quoteDetailed(const std::string& id, int quantity) const;

    // True if the purchase would be approved; if not, `reason` explains why.
    bool canPurchase(const std::string& id, int quantity,
                     std::string* reason = nullptr) const;

    // Buys immediately. Throws NotFoundError, QuotaExceededError,
    // BudgetExceededError or std::invalid_argument. On success the budget
    // and holdings are updated and the record is added to history.
    const PurchaseRecord& purchase(const std::string& id, int quantity);

    // Processes requests in order; each is approved or rejected on its own
    // (never throws for a rejected request). Every outcome is recorded.
    // EXTENSION POINT: priority ordering, all-or-nothing batches, ...
    std::vector<PurchaseRecord> processBatch(const std::vector<PurchaseRequest>& reqs);

    const std::vector<PurchaseRecord>& history() const { return history_; }
    Money totalSpent() const;   // post-tax; equals Budget::spent()
    Money totalPreTax() const;  // approved orders before tax
    Money totalTax() const;     // tax on approved orders

    void printReport(std::ostream& os) const;

private:
    PriceQuote price(const Resource& r, int quantity) const;
    PurchaseRecord& record(const Resource* r, const std::string& id, int qty,
                           const PriceQuote& q, bool approved, std::string reason);

    Catalog& catalog_;
    Budget& budget_;
    std::vector<PurchaseRecord> history_;
    TaxPolicy taxPolicy_;
    int nextOrderNo_ = 1;
};

}  // namespace bookmgmt
