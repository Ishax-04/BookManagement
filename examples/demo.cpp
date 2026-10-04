// Demo: builds a small catalog, sets a budget with per-category quotas,
// and runs a batch of purchase requests through the acquisition manager.

#include <iostream>
#include <sstream>
#include "bookmgmt/MT26166_Lending.h"
#include "bookmgmt/MT26166_CatalogIO.h"
#include "bookmgmt/bookmgmt.h"

using namespace bookmgmt;

int main() {
    Catalog catalog;

    catalog.emplace<Book>("B001", "Clean Code", std::vector<std::string>{"Robert C. Martin"},
                          "978-0132350884", "Prentice Hall", 2008, Money::of(450));
    catalog.emplace<Book>("B002", "The C++ Programming Language",
                          std::vector<std::string>{"Bjarne Stroustrup"}, "978-0321563842",
                          "Addison-Wesley", 2013, Money::of(1200), 4, Binding::Hardcover);
    catalog.emplace<ElectronicResource>("R001", "IEEE Xplore Digital Library", "IEEE", 2026,
                                        Money::of(150), "https://ieeexplore.example",
                                        LicenseModel::AnnualSubscription, Money::of(2000));
    catalog.emplace<ElectronicResource>("R002", "MATLAB Campus Licence", "MathWorks", 2026,
                                        Money::of(400), "https://licensing.example/matlab",
                                        LicenseModel::Perpetual);
    catalog.emplace<Journal>("J001", "Communications of the ACM", "0001-0782", "ACM", 2026,
                           Money::of(300), 12, 2);    
    catalog.emplace<EBook>("E001", "Design Patterns", std::vector<std::string>{"Gamma", "Helm"},
                         "978-0201633610", "Addison-Wesley", 1994, Money::of(80),
                         "https://ebooks.example/dp", FileFormat::EPUB, true,
                         LicenseModel::AnnualSubscription, Money::of(500));  
    catalog.emplace<AudioBook>("A001", "Atomic Habits", "James Clear", "Penguin", 2018,
                               Money::of(50), "https://audio.example/ah", 320,
                               LicenseModel::AnnualSubscription, Money::of(100));
    catalog.emplace<Thesis>("T001", "Deep Learning for Vision", "IIIT Delhi", "MTech",
                            "Dr. Rao", 2025);                                                

    std::cout << "=== Catalog ===\n";
    for (const Resource* r : catalog.all()) std::cout << r->summary() << "\n";

    std::cout << "\n=== Details of R001 ===\n" << catalog.get("R001");

    Budget budget(Money::of(30000));
    budget.setQuota(ResourceCategory::Book, {10, Money::of(8000)});
    budget.setQuota(ResourceCategory::ElectronicResource, {40, Money::of(12000)});
    budget.setQuota(ResourceCategory::Journal, {3, Money::of(2000)});
    budget.setQuota(ResourceCategory::EBook, {10, Money::of(2000)});
    budget.setQuota(ResourceCategory::AudioBook, {10, Money::of(1000)});
    budget.setQuota(ResourceCategory::Thesis, {5, Money::of(100)});

    AcquisitionManager acq(catalog, budget);

    std::cout << "\n=== Quotes ===\n";
    std::cout << "5 copies of B002  = " << acq.quote("B002", 5) << "\n";
    std::cout << "20 seats of R001  = " << acq.quote("R001", 20) << "  (incl. platform fee)\n";
    std::cout << "12 copies of B001 = " << acq.quote("B001", 12) << "  (10% bulk discount)\n";
    std::cout << "60 seats of R001  = " << acq.quote("R001", 60) << "  (seats beyond the 50th at half price)\n";

    acq.processBatch({
        {"B001", 4},   // 1800  ok
        {"B002", 4},   // 5760 ok (hardcover: 1200 + 20% = 1440 per copy)
        {"B001", 1},   // 450   rejected: book spend quota (200 left)
        {"R001", 20},  // 5000  ok
        {"R002", 25},  // 10000 rejected: e-resource unit quota (20 seats left)
        {"R002", 15},  // 6000  ok  -> e-resource spend 11000
        {"R002", 5},   // 2000  rejected: e-resource spend quota (1000 left)
        {"J001", 2},   // 1200 ok (300 x 2 copies x 2 years)
        {"E001", 5},   // 900 ok (500 fee + 5 seats x 80)
        {"A001", 4},   // 300 ok (100 fee + 4 seats x 50)
        {"T001", 2},   // 0 ok (theses are free)
        {"X999", 1},   // rejected: unknown id
    });

    std::cout << "\n=== Acquisition report ===\n";
    acq.printReport(std::cout);

    std::cout << "\n=== Budget ===\n";
    budget.print(std::cout);

    std::cout << "\n=== Holdings ===\n";
    for (const Resource* r : catalog.all())
        std::cout << "  " << r->id() << ": " << catalog.holdings(r->id())
                  << (r->isDigital() ? " seats" : " copies") << "\n";

    // Direct purchase: errors are reported with exceptions
    std::cout << "\n=== Direct purchase that breaks a quota ===\n";
    try {
        acq.purchase("B002", 1);
    } catch (const QuotaExceededError& e) {
        std::cout << "QuotaExceededError: " << e.what() << "\n";
    }
    std::cout << "\n=== Taxes (print 5%, electronic 18%) ===\n";
    Budget taxBudget(Money::of(6000));
    taxBudget.setQuota(ResourceCategory::Book, {10, Money::of(1000)});
    AcquisitionManager taxed(catalog, taxBudget);
    taxed.setTaxPolicy(TaxPolicy(500, 1800));
    taxed.processBatch({
        {"B001", 2},   // 900 + 45 tax = 945, within the 1000 book quota
        {"R001", 10},  // 3500 + 630 tax = 4130
        {"B001", 1},   // 450 + 22.50 = 472.50, rejected: only 55 of book quota left
    });
    taxed.printReport(std::cout);
        std::cout << "\n=== Title limit (at most 2 different books) ===\n";
    catalog.emplace<Book>("B003", "Refactoring", std::vector<std::string>{"Martin Fowler"},
                          "978-0134757599", "Addison-Wesley", 2018, Money::of(500));
    Budget titleBudget(Money::of(10000));
    titleBudget.setQuota(ResourceCategory::Book, {20, Money::of(8000), 2});
    AcquisitionManager titled(catalog, titleBudget);
    titled.processBatch({
        {"B001", 1},   // title 1 of 2: 450
        {"B003", 1},   // title 2 of 2: 500
        {"B001", 2},   // same title again is allowed: 900
        {"B002", 1},   // a third different title: rejected
    });
    titled.printReport(std::cout);
    titleBudget.print(std::cout);
    std::cout << "\n=== Cancellation ===\n";
    Budget cancelBudget(Money::of(5000));
    cancelBudget.setQuota(ResourceCategory::Book, {10, Money::of(3000)});
    AcquisitionManager canceller(catalog, cancelBudget);
    const int orderNo = canceller.purchase("B001", 3).orderNo;  // 1350
    std::cout << "B001 holdings after buying 3 more: " << catalog.holdings("B001") << "\n";
    canceller.cancel(orderNo);
    std::cout << "B001 holdings after cancelling:    " << catalog.holdings("B001") << "\n";
    canceller.printReport(std::cout);
    cancelBudget.print(std::cout);
    try {
        canceller.cancel(orderNo);
    } catch (const OrderNotCancellableError& e) {
        std::cout << "OrderNotCancellableError: " << e.what() << "\n";
    }
    try {
        canceller.cancel(99);
    } catch (const OrderNotFoundError& e) {
        std::cout << "OrderNotFoundError: " << e.what() << "\n";
    }
        {
        std::cout << "\n=== Department budgets ===\n";
        DepartmentBudgets depts;
        depts.add("Computer Science", Money::of(3000));
        depts.add("Physics", Money::of(1000))
            .setQuota(ResourceCategory::Book, {2, Money::of(900)});
        AcquisitionManager deptOrders(catalog, depts);
        deptOrders.processBatch({
            {"B001", 3, "Computer Science"},  // 1350
            {"B001", 2, "Physics"},           // 900
            {"B001", 1, "Physics"},           // over Physics' unit quota
            {"B001", 1, "Chemistry"},         // no such department
        });
        deptOrders.printReport(std::cout);
        depts.print(std::cout);
    }   
        {
        std::cout << "\n=== Quota warnings and year-end rollover ===\n";
        Budget year1(Money::of(10000));
        year1.setQuota(ResourceCategory::Book, {10, Money::of(8000)});
        AcquisitionManager orders(catalog, year1);
        orders.processBatch({{"B001", 7}, {"B001", 2}});  // 70% of units, then 90%
        orders.printReport(std::cout);
        std::cout << "Warning now: " << year1.warningFor(ResourceCategory::Book) << "\n";
        std::cout << "Unspent this year: " << year1.remaining()
                  << ", carrying 50% into next year\n";
        year1.nextYear(50).print(std::cout);
    }
        {
        std::cout << "\n=== All-or-nothing batch ===\n";
        Budget batchBudget(Money::of(5000));
        batchBudget.setQuota(ResourceCategory::Book, {5, Money::of(5000)});
        AcquisitionManager batcher(catalog, batchBudget);
        const std::vector<PurchaseRequest> reqs = {{"B001", 3}, {"B001", 3}};  // 6 > 5 units
        batcher.processBatch(reqs, BatchMode::AllOrNothing);
        batcher.printReport(std::cout);
        std::cout << "Spent after the all-or-nothing batch: " << batchBudget.spent() << "\n";
        std::cout << "\nSame batch, each request on its own:\n";
        batcher.processBatch(reqs);
        batcher.printReport(std::cout);
    }
        {
        std::cout << "\n=== Vendors ===\n";
        VendorList vendors;
        vendors.addOffer("B001", "BookWorld", Money::of(430));
        vendors.addOffer("B001", "PageTurner", Money::of(410));
        vendors.addOffer("B001", "ReadMore", Money::of(445));
        Budget vendorBudget(Money::of(10000));
        AcquisitionManager buyer(catalog, vendorBudget);
        buyer.setVendors(vendors);
        const VendorOffer* best = vendors.cheapest("B001");
        std::cout << "List price of B001: " << catalog.get("B001").unitPrice() << "\n";
        std::cout << "Cheapest vendor:    " << best->vendor << " at " << best->unitPrice << "\n";
        buyer.purchase("B001", 3);  // 3 x 410 = 1230
        buyer.purchase("B002", 1);  // no offers: list price (hardcover)
        buyer.printReport(std::cout);
    }
        {
        std::cout << "\n=== Searches ===\n";
        auto show = [](const std::string& label, const std::vector<const Resource*>& found) {
            std::cout << "  " << label << ":";
            for (const Resource* r : found) std::cout << " " << r->id();
            if (found.empty()) std::cout << " (none)";
            std::cout << "\n";
        };
        show("author contains \"stroustrup\"", catalog.searchAuthor("stroustrup"));
        show("author contains \"nobody\"", catalog.searchAuthor("nobody"));
        show("ISBN 978-0132350884", catalog.searchStandardNumber("978-0132350884"));
        show("ISBN 9780321563842 (no hyphen)", catalog.searchStandardNumber("9780321563842"));
        show("published 2008-2013", catalog.searchYears(2008, 2013));
        show("published 2025-2026", catalog.searchYears(2025, 2026));
    }
        {
        std::cout << "\n=== Save and load ===\n";
        std::stringstream file;
        saveCatalog(catalog, file);
        std::cout << file.str();
        const Catalog loaded = loadCatalog(file);
        std::cout << "Loaded back " << loaded.size() << " resources:\n";
        for (const Resource* r : loaded.all()) std::cout << "  " << r->summary() << "\n";
        try {
            std::istringstream bad("Spaceship|X1|Title|Pub|2020|100|0\n");
            (void)loadCatalog(bad);
        } catch (const CatalogFormatError& e) {
            std::cout << "CatalogFormatError: " << e.what() << "\n";
        }
    }
        {
        std::cout << "\n=== Lending ===\n";
        LendingDesk desk(catalog);
        auto attempt = [](const std::string& what, auto action) {
            try {
                action();
                std::cout << "  ok      " << what << "\n";
            } catch (const LibraryError& e) {
                std::cout << "  refused " << what << ": " << e.what() << "\n";
            }
        };
        attempt("asha borrows B003 (1 copy held)", [&] { desk.borrow("asha", "B003"); });
        attempt("ravi borrows B003", [&] { desk.borrow("ravi", "B003"); });
        attempt("asha returns B003", [&] { desk.giveBack("asha", "B003"); });
        attempt("ravi borrows B003", [&] { desk.borrow("ravi", "B003"); });
        for (int i = 1; i <= 6; ++i) {
            const std::string patron = "reader" + std::to_string(i);
            attempt(patron + " opens a session on E001 (5 seats)",
                    [&] { desk.openSession(patron, "E001"); });
        }
        attempt("reader1 closes the session", [&] { desk.closeSession("reader1", "E001"); });
        attempt("reader6 opens a session on E001", [&] { desk.openSession("reader6", "E001"); });
        attempt("asha borrows the e-book E001", [&] { desk.borrow("asha", "E001"); });
        std::cout << "  B003: " << catalog.onLoan("B003") << " of " << catalog.holdings("B003")
                  << " copies out;  E001: " << catalog.onLoan("E001") << " of "
                  << catalog.holdings("E001") << " seats in use\n";
    }
        {
        std::cout << "\n=== Currencies ===\n";
        const Money inr = Money::of(450);
        const Money usd = Money::of(12, 50, "USD");
        std::cout << "inr = " << inr << ", usd = " << usd << "  (the default currency is INR)\n";
        std::cout << "usd + usd = " << usd + usd << "\n";
        try {
            std::cout << "inr + usd = " << inr + usd << "\n";
        } catch (const CurrencyMismatchError& e) {
            std::cout << "adding: CurrencyMismatchError: " << e.what() << "\n";
        }
        try {
            std::cout << "inr < usd is " << (inr < usd) << "\n";
        } catch (const CurrencyMismatchError& e) {
            std::cout << "comparing: CurrencyMismatchError: " << e.what() << "\n";
        }
    }
    return 0;
}
