#pragma once
// AcquisitionManager: turns purchase requests into orders, enforcing the
// Budget's quotas, updating Catalog holdings and keeping an order history.

#include <iosfwd>
#include <set>
#include <string>
#include <vector>

#include "bookmgmt/Budget.h"
#include "bookmgmt/Catalog.h"
#include "bookmgmt/MT26166_Departments.h"
#include "bookmgmt/MT26166_Tax.h"
#include "bookmgmt/MT26166_Vendors.h"

namespace bookmgmt {

struct PurchaseRequest {
    std::string resourceId;
    int quantity;  // copies for print, seats for electronic
    std::string department = {};  // department charged (empty: the manager's single budget)
};

struct PurchaseRecord {
    int orderNo;
    std::string resourceId;
    std::string title;
    ResourceCategory category;
    int quantity;
    Money cost;  // total charged to the budget, including tax
    bool approved;
    std::string reason;  // why it was rejected; empty if approved
    Money preTaxCost;    // cost before tax
    Money tax;           // tax added (cost == preTaxCost + tax)
    bool isCancellation = false;  // true for the record that cancels an order
    int cancelsOrder = 0;         // order number cancelled (0 if not a cancellation)
    std::string department = {};  // department charged (empty if none)
    std::string warning = {};     // set when the category is past 80% of a quota
    std::string vendor = {};      // vendor the order was bought from (empty if none)
};

// Price of a request: what the resource costs, the tax on it, and the total.
struct PriceQuote {
    Money preTax;
    Money tax;
    Money total;
    std::string vendor = {};  // cheapest vendor used for the price (empty if none)
};
// How processBatch treats a batch of requests.
enum class BatchMode {
    Independent,  // each request is approved or rejected on its own (the default)
    AllOrNothing  // if any request would be rejected, nothing is bought
};

class AcquisitionManager {
public:
    // One shared budget. Requests may leave the department empty.
    AcquisitionManager(Catalog& catalog, Budget& budget);
    // One budget per department. Every request must name a department.
    AcquisitionManager(Catalog& catalog, DepartmentBudgets& departments);

    // Tax rates (default: no tax). Quotas and the budget are checked against
    // the post-tax cost.
    void setTaxPolicy(const TaxPolicy& policy) { taxPolicy_ = policy; }
    const TaxPolicy& taxPolicy() const { return taxPolicy_; }
    
    // Vendors: if a resource has offers, every quote and purchase uses the
    // cheapest one (otherwise its list price). The list is not copied, so it
    // must outlive the manager.
    void setVendors(const VendorList& vendors) { vendors_ = &vendors; }

    // Total payable for a request, including tax, without buying anything.
    // Throws NotFoundError.
    Money quote(const std::string& id, int quantity) const;
    // Same, split into pre-tax, tax and total.
    PriceQuote quoteDetailed(const std::string& id, int quantity) const;

    // True if the purchase would be approved; if not, `reason` explains why.
    bool canPurchase(const std::string& id, int quantity,
                     std::string* reason = nullptr,
                     const std::string& department = {}) const;

    // Buys immediately. Throws NotFoundError, UnknownDepartmentError,
    // QuotaExceededError, BudgetExceededError or std::invalid_argument. On
    // success the budget and holdings are updated and the record is added to
    // history.
    const PurchaseRecord& purchase(const std::string& id, int quantity,
                                   const std::string& department = {});

    // Cancels an approved order: refunds the budget and quota usage and removes
    // the copies/seats from the holdings. The original record stays in history
    // and a separate cancellation record (with the refunded amounts) is added.
    // Throws OrderNotFoundError, OrderNotCancellableError (rejected order,
    // cancellation record, or already cancelled) or NotFoundError.
    const PurchaseRecord& cancel(int orderNo);

    // Processes requests in order; each is approved or rejected on its own
    // (never throws for a rejected request). Every outcome is recorded.
    // EXTENSION POINT: priority ordering, all-or-nothing batches, ...
    std::vector<PurchaseRecord> processBatch(const std::vector<PurchaseRequest>& reqs,
                                             BatchMode mode = BatchMode::Independent);

    const std::vector<PurchaseRecord>& history() const { return history_; }
    // Totals count approved purchases and subtract cancellations.
    Money totalSpent() const;   // post-tax; equals Budget::spent()
    Money totalPreTax() const;  // before tax
    Money totalTax() const;     // tax

    void printReport(std::ostream& os) const;

private:
    PriceQuote price(const Resource& r, int quantity) const;
    // The budget a request is charged to; nullptr (and `why` set) if there is none.
    Budget* budgetFor(const std::string& department, std::string& why) const;
    PurchaseRecord& record(const Resource* r, const std::string& id, int qty,
                           const PriceQuote& q, bool approved, std::string reason,
                           const std::string& department = {});

    Catalog& catalog_;
    Budget* budget_ = nullptr;                  // used when no department is named
    DepartmentBudgets* departments_ = nullptr;  // used when a department is named
    std::vector<PurchaseRecord> history_;
    std::set<int> cancelled_;  // order numbers already cancelled
    TaxPolicy taxPolicy_;
    const VendorList* vendors_ = nullptr;
    int nextOrderNo_ = 1;
};

}  // namespace bookmgmt