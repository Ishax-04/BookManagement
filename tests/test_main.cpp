// Minimal self-contained test runner (plain assert, no external framework).
// Note: assert() is disabled when NDEBUG is defined (e.g. a Release build).

// Always enable assert() in this test file, even in Release builds.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <cstdio>
#include <typeinfo>
#include <vector>

#include "bookmgmt/MT26166_Lending.h"
#include "bookmgmt/MT26166_AudioBook.h"
#include "bookmgmt/MT26166_CatalogIO.h"
#include "bookmgmt/MT26166_EBook.h"
#include "bookmgmt/MT26166_Journal.h"
#include "bookmgmt/MT26166_Thesis.h"

#include "bookmgmt/bookmgmt.h"

using namespace bookmgmt;

// Returns true if calling f() throws an exception of type Ex.
template <typename Ex, typename F>
static bool throwsType(F f) {
    try {
        f();
    } catch (const Ex&) {
        return true;
    } catch (...) {
        return false;
    }
    return false;
}

static void testMoney() {
    assert(Money::of(12, 5).toString() == "12.05");
    assert(Money::of(-3, 50).toString() == "-3.50");
    assert(Money::fromMinor(7).toString() == "0.07");
    assert(Money::of(10) + Money::of(0, 50) == Money::fromMinor(1050));
    assert(Money::of(3) * 4 == Money::of(12));
    assert(Money::of(1) < Money::of(2));
    assert(throwsType<std::invalid_argument>([&] { (void)(Money::of(1, 100)); }));
}

static void testResourcesAndCost() {
    Book b("B1", "T", {"A", "B", "C"}, "isbn", "P", 2020, Money::of(100));
    assert(b.category() == ResourceCategory::Book);
    assert(!b.isDigital());
    assert(b.costFor(3) == Money::of(300));
    assert(throwsType<std::invalid_argument>([&] { (void)(b.costFor(0)); }));
    assert(joinAuthors(b.authors()) == "A, B and C");

    ElectronicResource e("R1", "DB", "P", 2026, Money::of(10), "url",
                         LicenseModel::AnnualSubscription, Money::of(100));
    assert(e.isDigital());
    assert(e.costFor(5) == Money::of(150));

    assert(e.category() == ResourceCategory::ElectronicResource);

    // Polymorphism through a base-class reference
    const Resource& r = e;
    assert(r.costFor(1) == Money::of(110));
    std::ostringstream os;
    os << r;
    assert(os.str().find("platform fee: 100.00") != std::string::npos);

    assert(throwsType<std::invalid_argument>([&] { (void)(Book("", "T", {}, "", "", 2000, Money::of(1))); }));
    assert(throwsType<std::invalid_argument>([&] { (void)(Book("B", "T", {}, "", "", 2000, Money::fromMinor(-1))); }));
}

static void testCatalog() {
    Catalog c;
    c.emplace<Book>("B1", "Clean Code", std::vector<std::string>{"M"}, "i", "P", 2008,
                    Money::of(1));
    c.emplace<Book>("B2", "Clean Architecture", std::vector<std::string>{"M"}, "i", "P",
                    2017, Money::of(1));
    c.emplace<ElectronicResource>("R1", "ACM Digital Library", "ACM", 2026, Money::of(1),
                                  "url");

    assert(c.size() == 3);
    assert(c.contains("B1"));
    assert(c.find("nope") == nullptr);
    assert(throwsType<NotFoundError>([&] { (void)(c.get("nope")); }));
    assert(throwsType<DuplicateIdError>([&] { (void)(c.emplace<Book>("B1", "dup", std::vector<std::string>{}, "", "", 1, Money::of(1))); }));

    assert(c.searchTitle("clean").size() == 2);
    assert(c.byCategory(ResourceCategory::ElectronicResource).size() == 1);
    assert(c.where([](const Resource& r) { return r.isDigital(); }).size() == 1);

    assert(c.holdings("B1") == 0);
    c.addHoldings("B1", 3);
    assert(c.holdings("B1") == 3);
    assert(throwsType<std::invalid_argument>([&] { (void)(c.addHoldings("B1", -5)); }));

    c.remove("R1");
    assert(c.size() == 2);
    assert(throwsType<NotFoundError>([&] { (void)(c.remove("R1")); }));
}

static void testBudget() {
    Budget b(Money::of(1000));
    b.setQuota(ResourceCategory::Book, {5, Money::of(400)});

    assert(b.check(ResourceCategory::Book, 2, Money::of(200)).empty());
    assert(!b.check(ResourceCategory::Book, 6, Money::of(10)).empty());   // units
    assert(!b.check(ResourceCategory::Book, 1, Money::of(401)).empty());  // spend
    assert(!b.check(ResourceCategory::ElectronicResource, 1, Money::of(1001)).empty());  // overall
    assert(b.check(ResourceCategory::ElectronicResource, 1, Money::of(900)).empty());    // no quota

    b.commit(ResourceCategory::Book, 4, Money::of(300));
    assert(b.spent() == Money::of(300));
    assert(*b.unitsRemaining(ResourceCategory::Book) == 1);
    assert(*b.spendRemaining(ResourceCategory::Book) == Money::of(100));
    assert(!b.unitsRemaining(ResourceCategory::ElectronicResource).has_value());

    assert(throwsType<QuotaExceededError>([&] { (void)(b.commit(ResourceCategory::Book, 2, Money::of(10))); }));
    assert(throwsType<BudgetExceededError>([&] { (void)(b.commit(ResourceCategory::ElectronicResource, 1, Money::of(800))); }));
    assert(throwsType<std::invalid_argument>([&] { (void)(b.commit(ResourceCategory::ElectronicResource, 0, Money::of(1))); }));
    assert(b.spent() == Money::of(300));  // failed commits changed nothing
}

static void testAcquisition() {
    Catalog c;
    c.emplace<Book>("B1", "Book", std::vector<std::string>{"A"}, "i", "P", 2020,
                    Money::of(100));
    c.emplace<ElectronicResource>("R1", "DB", "P", 2026, Money::of(10), "url",
                                  LicenseModel::AnnualSubscription, Money::of(50));
    Budget b(Money::of(500));
    b.setQuota(ResourceCategory::Book, {3, Money::of(1000)});
    AcquisitionManager acq(c, b);

    assert(acq.quote("R1", 5) == Money::of(100));
    std::string why;
    assert(acq.canPurchase("B1", 3, &why) && why.empty());
    assert(!acq.canPurchase("B1", 4, &why) && !why.empty());
    assert(!acq.canPurchase("nope", 1, &why));

    const auto& rec = acq.purchase("B1", 2);
    assert(rec.approved && rec.cost == Money::of(200) && rec.orderNo == 1);
    assert(c.holdings("B1") == 2);

    assert(throwsType<QuotaExceededError>([&] { (void)(acq.purchase("B1", 2)); }));
    assert(throwsType<NotFoundError>([&] { (void)(acq.purchase("nope", 1)); }));
    assert(acq.history().size() == 1);  // exceptions don't record

    auto res = acq.processBatch({{"R1", 10}, {"R1", 100}, {"B1", 1}, {"zzz", 1}, {"B1", 0}});
    assert(res.size() == 5);
    assert(res[0].approved && res[0].cost == Money::of(150));
    assert(!res[1].approved);  // 800 (seats past the 50th half price) > remaining 150
    assert(res[2].approved);
    assert(!res[3].approved && res[3].reason.find("not found") != std::string::npos);
    assert(!res[4].approved);
    assert(acq.totalSpent() == Money::of(450));
    assert(b.spent() == acq.totalSpent());
    assert(c.holdings("R1") == 10 && c.holdings("B1") == 3);
    assert(acq.history().size() == 6);
}
static void testJournal() {
    Journal j("J1", "Nature", "0028-0836", "Springer", 2026, Money::of(100), 52, 3);
    assert(j.category() == ResourceCategory::Journal);
    assert(!j.isDigital());
    assert(j.costFor(2) == Money::of(600));  // 100 * 2 copies * 3 years
    assert(throwsType<std::invalid_argument>([&] { (void)j.costFor(0); }));
    assert(throwsType<std::invalid_argument>([&] {
        (void)Journal("J2", "T", "i", "P", 2026, Money::of(1), 12, 0);
    }));
    Journal def("J3", "T", "i", "P", 2026, Money::of(10), 12);
    assert(def.subscriptionYears() == 1);

    std::ostringstream os;
    os << j;
    assert(os.str().find("issn: 0028-0836") != std::string::npos);

    Budget b(Money::of(1000));
    b.setQuota(ResourceCategory::Journal, {2, Money::of(500)});
    assert(!b.check(ResourceCategory::Journal, 3, Money::of(10)).empty());
}
static void testEBook() {
    EBook e("E1", "Design Patterns", {"Gamma", "Helm"}, "978-0201633610", "AW", 1994,
            Money::of(20), "url", FileFormat::EPUB, true,
            LicenseModel::AnnualSubscription, Money::of(100));
    assert(e.category() == ResourceCategory::EBook);
    assert(e.isDigital());
    assert(e.costFor(5) == Money::of(200));  // inherited: 100 fee + 20 * 5
    assert(e.format() == FileFormat::EPUB && e.drmProtected());

    const ElectronicResource& base = e;  // usable as its base class
    assert(base.platformFee() == Money::of(100));

    std::ostringstream os;
    os << e;
    const std::string text = os.str();
    assert(text.find("platform fee: 100.00") != std::string::npos);  // inherited
    assert(text.find("format: EPUB") != std::string::npos);          // new
    assert(text.find("platform fee") < text.find("format: EPUB"));   // parent first

    Budget b(Money::of(1000));
    b.setQuota(ResourceCategory::EBook, {1, Money::of(500)});
    assert(!b.check(ResourceCategory::EBook, 2, Money::of(10)).empty());
    assert(b.check(ResourceCategory::ElectronicResource, 2, Money::of(10)).empty());
}
static void testAudioBookAndThesis() {
    AudioBook a("A1", "Atomic Habits", "James Clear", "Penguin", 2018, Money::of(50),
                "url", 320, LicenseModel::AnnualSubscription, Money::of(100));
    assert(a.category() == ResourceCategory::AudioBook);
    assert(a.isDigital());
    assert(a.costFor(4) == Money::of(300));  // inherited: 100 fee + 50 * 4
    assert(a.durationMinutes() == 320 && a.narrator() == "James Clear");
    assert(throwsType<std::invalid_argument>([&] {
        (void)AudioBook("A2", "T", "N", "P", 2020, Money::of(1), "u", 0);
    }));
    std::ostringstream os;
    os << a;
    assert(os.str().find("narrator: James Clear") != std::string::npos);

    Thesis t("T1", "Deep Learning for Vision", "IIIT Delhi", "MTech", "Dr. Rao", 2025);
    assert(t.category() == ResourceCategory::Thesis);
    assert(!t.isDigital());
    assert(t.unitPrice().isZero());
    assert(t.costFor(3).isZero());  // free by default
    assert(t.university() == "IIIT Delhi" && t.supervisor() == "Dr. Rao");

    Thesis paid("T2", "T", "U", "PhD", "S", 2024, Money::of(25));
    assert(paid.costFor(2) == Money::of(50));  // default Resource pricing

    Budget b(Money::of(100));
    b.setQuota(ResourceCategory::Thesis, {1, Money::of(0)});
    assert(b.check(ResourceCategory::Thesis, 1, t.costFor(1)).empty());
}
static void testHardcoverPricing() {
    Book paper("P", "T", {"A"}, "i", "Pub", 2020, Money::of(100));
    Book hard("H", "T", {"A"}, "i", "Pub", 2020, Money::of(100), 1, Binding::Hardcover);
    assert(paper.costFor(2) == Money::of(200));
    assert(hard.costFor(2) == Money::of(240));  // 20% more
    assert(hard.unitPrice() == Money::of(100));  // listed price unchanged
    Book odd("O", "T", {"A"}, "i", "Pub", 2020, Money::fromMinor(333), 1, Binding::Hardcover);
    assert(odd.costFor(1) == Money::fromMinor(400));  // 399.6 rounds to 400
    assert(throwsType<std::invalid_argument>([&] { (void)hard.costFor(0); }));
    const Resource& r = hard;  // virtual dispatch
    assert(r.costFor(1) == Money::of(120));
    assert(Money::of(10).scaled(120, 100) == Money::of(12));
}
static void testBulkDiscounts() {
    Book b("B", "T", {"A"}, "i", "P", 2020, Money::of(100));
    assert(b.costFor(9) == Money::of(900));
    assert(b.costFor(10) == Money::of(900));  // 1000 - 10%
    assert(b.costFor(20) == Money::of(1800));
    Book h("H", "T", {"A"}, "i", "P", 2020, Money::of(100), 1, Binding::Hardcover);
    assert(h.costFor(10) == Money::of(1080));  // 1000 * 1.2 * 0.9

    Journal j("J", "T", "i", "P", 2026, Money::of(100), 12, 2);
    assert(j.costFor(5) == Money::of(1000));
    assert(j.costFor(10) == Money::of(1800));  // 2000 - 10%

    Thesis t("T", "T", "U", "PhD", "S", 2024, Money::of(10));
    assert(t.costFor(9) == Money::of(90));
    assert(t.costFor(10) == Money::of(90));  // 100 - 10%

    ElectronicResource e("E", "DB", "P", 2026, Money::of(10), "url",
                         LicenseModel::AnnualSubscription, Money::of(100));
    assert(e.costFor(10) == Money::of(200));  // no print discount for e-resources
    assert(e.costFor(50) == Money::of(600));
    assert(e.costFor(51) == Money::of(605));  // 51st seat at half price
    assert(e.costFor(100) == Money::of(850));  // 100 + 500 + 50 * 5

    EBook eb("EB", "T", {"A"}, "i", "P", 2020, Money::of(20), "url", FileFormat::PDF,
             false);
    assert(eb.costFor(52) == Money::of(1020));  // inherited: 50 * 20 + 2 * 10
}
static void testTaxes() {
    Catalog c;
    c.emplace<Book>("B1", "Book", std::vector<std::string>{"A"}, "i", "P", 2020,
                    Money::of(100));
    c.emplace<ElectronicResource>("R1", "DB", "P", 2026, Money::of(10), "url",
                                  LicenseModel::AnnualSubscription, Money::of(50));
    Budget b(Money::of(1000));
    b.setQuota(ResourceCategory::Book, {10, Money::of(205)});
    AcquisitionManager acq(c, b);

    assert(acq.quote("B1", 2) == Money::of(200));  // default policy: no tax
    acq.setTaxPolicy(TaxPolicy(500, 1800));          // 5% print, 18% electronic

    const PriceQuote q = acq.quoteDetailed("B1", 2);
    assert(q.preTax == Money::of(200) && q.tax == Money::of(10) && q.total == Money::of(210));
    assert(acq.quote("R1", 5) == Money::of(118));  // 100 + 18%

    // Quotas use the post-tax cost: 200 fits the 205 quota, 210 does not.
    std::string why;
    assert(!acq.canPurchase("B1", 2, &why));
    assert(why.find("spend quota") != std::string::npos);
    assert(throwsType<QuotaExceededError>([&] { (void)acq.purchase("B1", 2); }));

    const PurchaseRecord& rec = acq.purchase("B1", 1);  // 100 + 5 = 105
    assert(rec.cost == Money::of(105) && rec.preTaxCost == Money::of(100));
    assert(rec.tax == Money::of(5));
    acq.purchase("R1", 5);  // 100 + 18 = 118

    assert(acq.totalPreTax() == Money::of(200));
    assert(acq.totalTax() == Money::of(23));
    assert(acq.totalSpent() == Money::of(223));
    assert(acq.totalSpent() == b.spent());  // budget is charged post-tax

    std::ostringstream os;
    acq.printReport(os);
    assert(os.str().find("Total pre-tax") != std::string::npos);
    assert(os.str().find("Total spent (post-tax): 223.00") != std::string::npos);

    assert(throwsType<std::invalid_argument>([&] { (void)TaxPolicy(-1, 0); }));
}
static void testTitleLimit() {
    Budget b(Money::of(10000));
    b.setQuota(ResourceCategory::Book, {100, Money::of(5000), 2});  // at most 2 titles
    assert(*b.titlesRemaining(ResourceCategory::Book) == 2);

    b.commit(ResourceCategory::Book, 1, Money::of(10), "B1");
    b.commit(ResourceCategory::Book, 1, Money::of(10), "B2");
    assert(b.usageFor(ResourceCategory::Book).titles == 2);
    assert(*b.titlesRemaining(ResourceCategory::Book) == 0);

    // A third different title is refused; more copies of a known title are fine.
    assert(b.check(ResourceCategory::Book, 1, Money::of(10), "B3").find("title quota") !=
           std::string::npos);
    assert(b.check(ResourceCategory::Book, 5, Money::of(50), "B1").empty());
    b.commit(ResourceCategory::Book, 5, Money::of(50), "B1");
    assert(b.usageFor(ResourceCategory::Book).titles == 2);  // B1 not counted twice

    const Money before = b.spent();
    assert(throwsType<QuotaExceededError>([&] {
        b.commit(ResourceCategory::Book, 1, Money::of(10), "B3");
    }));
    assert(b.spent() == before && b.usageFor(ResourceCategory::Book).titles == 2);

    // Other categories, and quotas without a title limit, are unaffected.
    b.setQuota(ResourceCategory::Journal, {10, Money::of(1000)});
    assert(!b.titlesRemaining(ResourceCategory::Journal).has_value());
    b.commit(ResourceCategory::Journal, 1, Money::of(10), "J1");
    b.commit(ResourceCategory::Journal, 1, Money::of(10), "J2");
    b.commit(ResourceCategory::Journal, 1, Money::of(10), "J3");
    assert(b.usageFor(ResourceCategory::Journal).titles == 3);

    // Through the AcquisitionManager.
    Catalog c;
    for (const char* id : {"B1", "B2", "B3"})
        c.emplace<Book>(id, id, std::vector<std::string>{"A"}, "i", "P", 2020, Money::of(10));
    Budget b2(Money::of(1000));
    b2.setQuota(ResourceCategory::Book, {100, Money::of(1000), 2});
    AcquisitionManager acq(c, b2);
    acq.purchase("B1", 1);
    acq.purchase("B2", 1);
    acq.purchase("B1", 2);  // same title again: allowed
    std::string why;
    assert(!acq.canPurchase("B3", 1, &why));
    assert(why.find("title quota") != std::string::npos);
    assert(throwsType<QuotaExceededError>([&] { (void)acq.purchase("B3", 1); }));
    const auto res = acq.processBatch({{"B1", 1}, {"B3", 1}});
    assert(res[0].approved && !res[1].approved);
}
static void testCancellation() {
    Catalog c;
    c.emplace<Book>("B1", "Book", std::vector<std::string>{"A"}, "i", "P", 2020,
                    Money::of(100));
    c.emplace<ElectronicResource>("R1", "DB", "P", 2026, Money::of(10), "url",
                                  LicenseModel::AnnualSubscription, Money::of(50));
    Budget b(Money::of(2000));
    b.setQuota(ResourceCategory::Book, {10, Money::of(500), 2});
    AcquisitionManager acq(c, b);
    acq.setTaxPolicy(TaxPolicy(500, 0));  // 5% on print

    const int o1 = acq.purchase("B1", 3).orderNo;  // 300 + 15 tax = 315
    assert(b.spent() == Money::of(315) && c.holdings("B1") == 3);
    assert(b.usageFor(ResourceCategory::Book).titles == 1);

    const PurchaseRecord cr = acq.cancel(o1);  // copy: history may grow later
    assert(cr.isCancellation && cr.approved && cr.cancelsOrder == o1);
    assert(cr.orderNo != o1 && cr.cost == Money::of(315) && cr.quantity == 3);

    // Budget, quota usage and holdings are all given back.
    assert(b.spent().isZero() && c.holdings("B1") == 0);
    assert(b.usageFor(ResourceCategory::Book).units == 0);
    assert(b.usageFor(ResourceCategory::Book).spent.isZero());
    assert(b.usageFor(ResourceCategory::Book).titles == 0);
    assert(*b.unitsRemaining(ResourceCategory::Book) == 10);
    assert(*b.spendRemaining(ResourceCategory::Book) == Money::of(500));
    assert(*b.titlesRemaining(ResourceCategory::Book) == 2);

    // The original record is kept, and a separate cancellation record is added.
    assert(acq.history().size() == 2);
    assert(!acq.history()[0].isCancellation && acq.history()[0].approved);
    assert(acq.history()[0].cost == Money::of(315));
    assert(acq.history()[1].isCancellation);
    assert(acq.totalSpent().isZero() && acq.totalPreTax().isZero() && acq.totalTax().isZero());
    assert(acq.totalSpent() == b.spent());

    std::ostringstream os;
    acq.printReport(os);
    assert(os.str().find("CANCELED") != std::string::npos);
    assert(os.str().find("(cancels #1)") != std::string::npos);

    // Things that cannot be cancelled.
    assert(throwsType<OrderNotCancellableError>([&] { (void)acq.cancel(o1); }));  // twice
    assert(throwsType<OrderNotCancellableError>([&] { (void)acq.cancel(cr.orderNo); }));
    assert(throwsType<OrderNotFoundError>([&] { (void)acq.cancel(999); }));
    const auto rejected = acq.processBatch({{"nope", 1}});
    assert(!rejected[0].approved);
    assert(throwsType<OrderNotCancellableError>([&] { (void)acq.cancel(rejected[0].orderNo); }));
    assert(b.spent().isZero());  // failed cancellations changed nothing

    // The freed quota can be used again.
    acq.purchase("B1", 4);  // 400 + 20 = 420, within the 500 spend quota
    assert(b.spent() == Money::of(420));

    // A title stays counted until all of its units are cancelled.
    b.setQuota(ResourceCategory::Book, {10, Money::of(1000), 2});  // room for one more
    const int o2 = acq.purchase("B1", 1).orderNo;  // second order for the same title
    assert(b.usageFor(ResourceCategory::Book).titles == 1);
    acq.cancel(o2);
    assert(b.usageFor(ResourceCategory::Book).titles == 1);  // 4 units of B1 remain
    assert(c.holdings("B1") == 4);

    // Electronic resources: seats are removed from the holdings.
    const int o3 = acq.purchase("R1", 5).orderNo;  // 50 + 50 = 100, no tax
    assert(c.holdings("R1") == 5);
    acq.cancel(o3);
    assert(c.holdings("R1") == 0);

    // Budget::refund refuses to refund more than was spent.
    assert(throwsType<std::invalid_argument>([&] {
        b.refund(ResourceCategory::Book, 100, Money::of(1));
    }));
}
static void testDepartments() {
    Catalog c;
    c.emplace<Book>("B1", "Book", std::vector<std::string>{"A"}, "i", "P", 2020,
                    Money::of(100));
    DepartmentBudgets depts;
    depts.add("Computer Science", Money::of(500));
    depts.add("Physics", Money::of(300)).setQuota(ResourceCategory::Book, {2, Money::of(200)});
    assert(depts.has("Physics") && !depts.has("Chemistry"));
    assert(throwsType<std::invalid_argument>([&] { depts.add("Physics", Money::of(1)); }));
    assert(throwsType<UnknownDepartmentError>([&] { (void)depts.get("Chemistry"); }));

    AcquisitionManager acq(c, depts);

    // Each department is charged to its own budget.
    const PurchaseRecord r1 = acq.purchase("B1", 3, "Computer Science");  // 300
    assert(r1.approved && r1.department == "Computer Science");
    assert(depts.get("Computer Science").spent() == Money::of(300));
    assert(depts.get("Physics").spent().isZero());

    // Quotas are per department: Physics may buy at most 2 units.
    assert(throwsType<QuotaExceededError>([&] { (void)acq.purchase("B1", 3, "Physics"); }));
    assert(acq.purchase("B1", 2, "Physics").approved);  // 200
    assert(depts.get("Physics").spent() == Money::of(200));
    assert(*depts.get("Physics").unitsRemaining(ResourceCategory::Book) == 0);

    // One department running out does not affect the other.
    assert(throwsType<BudgetExceededError>(
        [&] { (void)acq.purchase("B1", 3, "Computer Science"); }));  // 300 > 200 left
    assert(depts.get("Computer Science").remaining() == Money::of(200));

    // Unknown or missing department.
    assert(throwsType<UnknownDepartmentError>([&] { (void)acq.purchase("B1", 1, "Chemistry"); }));
    assert(throwsType<UnknownDepartmentError>([&] { (void)acq.purchase("B1", 1); }));
    std::string why;
    assert(!acq.canPurchase("B1", 1, &why, "Chemistry") && why == "unknown department: Chemistry");
    assert(acq.canPurchase("B1", 1, nullptr, "Computer Science"));

    // Batches: each request names its department.
    const auto res = acq.processBatch({{"B1", 1, "Computer Science"},
                                       {"B1", 1, "Chemistry"},
                                       {"B1", 1, "Physics"}});
    assert(res[0].approved && res[0].department == "Computer Science");
    assert(!res[1].approved && res[1].reason == "unknown department: Chemistry");
    assert(!res[2].approved && res[2].department == "Physics");  // Physics unit quota is full
    assert(depts.get("Computer Science").spent() == Money::of(400));

    // Cancelling refunds the department that was charged.
    acq.cancel(r1.orderNo);
    assert(depts.get("Computer Science").spent() == Money::of(100));
    assert(depts.get("Physics").spent() == Money::of(200));
    assert(acq.totalSpent() ==
           depts.get("Computer Science").spent() + depts.get("Physics").spent());
    assert(c.holdings("B1") == 3);  // 3 + 2 + 1 bought, 3 cancelled

    std::ostringstream os;
    acq.printReport(os);
    assert(os.str().find("{Physics}") != std::string::npos);

    // A manager with one shared budget still works as before.
    Budget solo(Money::of(1000));
    AcquisitionManager plain(c, solo);
    assert(plain.purchase("B1", 1).approved);
    assert(throwsType<UnknownDepartmentError>([&] { (void)plain.purchase("B1", 1, "Physics"); }));
}
static void testQuotaWarnings() {
    Budget b(Money::of(1000));
    b.setQuota(ResourceCategory::Book, {10, Money::of(500)});
    b.setQuota(ResourceCategory::Journal, {100, Money::of(100)});
    b.setQuota(ResourceCategory::Thesis, {100, Money::of(100)});

    assert(b.warningFor(ResourceCategory::Book).empty());
    b.commit(ResourceCategory::Book, 8, Money::of(300));  // exactly 80% of the units
    assert(b.warningFor(ResourceCategory::Book).empty());
    b.commit(ResourceCategory::Book, 1, Money::of(10));   // 90% of the units
    const std::string w = b.warningFor(ResourceCategory::Book);
    assert(w.find("Book") != std::string::npos);
    assert(w.find("units 9/10") != std::string::npos);
    assert(w.find("spend") == std::string::npos);  // spend is only 62%

    b.commit(ResourceCategory::Journal, 1, Money::of(81));  // 81% of the spend quota
    const std::string j = b.warningFor(ResourceCategory::Journal);
    assert(j.find("spend 81.00/100.00") != std::string::npos);
    assert(j.find("units") == std::string::npos);

    b.commit(ResourceCategory::Thesis, 1, Money::of(80));  // exactly 80% of the spend
    assert(b.warningFor(ResourceCategory::Thesis).empty());
    assert(b.warningFor(ResourceCategory::EBook).empty());  // no quota, no warning

    // The warning is attached to approved orders and shown in the report.
    Catalog c;
    c.emplace<Book>("B1", "Book", std::vector<std::string>{"A"}, "i", "P", 2020,
                    Money::of(100));
    Budget b2(Money::of(10000));
    b2.setQuota(ResourceCategory::Book, {10, Money::of(5000)});
    AcquisitionManager acq(c, b2);
    assert(acq.purchase("B1", 8).warning.empty());
    const PurchaseRecord r = acq.purchase("B1", 1);
    assert(r.warning.find("Book") != std::string::npos);
    const auto res = acq.processBatch({{"B1", 1}, {"B1", 1}});
    assert(res[0].approved && !res[0].warning.empty());
    assert(!res[1].approved && res[1].warning.empty());
    std::ostringstream os;
    acq.printReport(os);
    assert(os.str().find("warning: Book is past 80%") != std::string::npos);
}

static void testRollover() {
    Budget b(Money::of(1000));
    b.setQuota(ResourceCategory::Book, {10, Money::of(500), 3});
    b.commit(ResourceCategory::Book, 4, Money::of(310), "B1");  // 690 left over

    const Budget next = b.nextYear(50);  // carry 50% of 690 = 345
    assert(next.total() == Money::of(1345));
    assert(next.spent().isZero() && next.remaining() == Money::of(1345));
    assert(next.usageFor(ResourceCategory::Book).units == 0);
    const auto q = next.quotaFor(ResourceCategory::Book);
    assert(q && q->maxUnits == 10 && q->maxSpend == Money::of(500) && q->maxTitles == 3);
    assert(!next.quotaFor(ResourceCategory::Journal));

    assert(b.spent() == Money::of(310));  // this year's budget is untouched
    assert(b.nextYear(0).total() == Money::of(1000));
    assert(b.nextYear(100).total() == Money::of(1690));
    assert(b.nextYear(50, Money::of(2000)).total() == Money::of(2345));
    assert(throwsType<std::invalid_argument>([&] { (void)b.nextYear(-1); }));
    assert(throwsType<std::invalid_argument>([&] { (void)b.nextYear(101); }));

    // Rounding: half of 10.01 is 5.005, which rounds to 5.01.
    assert(Budget(Money::fromMinor(1001)).nextYear(50).total() == Money::fromMinor(1502));
}
static void testAllOrNothingBatch() {
    Catalog c;
    c.emplace<Book>("B1", "One", std::vector<std::string>{"A"}, "i1", "P", 2020,
                    Money::of(100));
    c.emplace<Book>("B2", "Two", std::vector<std::string>{"A"}, "i2", "P", 2020,
                    Money::of(100));
    Budget b(Money::of(1000));
    b.setQuota(ResourceCategory::Book, {5, Money::of(1000)});
    AcquisitionManager acq(c, b);

    // Each request fits alone (3 and 4 units), but together they break the
    // 5-unit quota: nothing is bought.
    const auto res1 = acq.processBatch({{"B1", 3}, {"B1", 4}}, BatchMode::AllOrNothing);
    assert(res1.size() == 2 && !res1[0].approved && !res1[1].approved);
    assert(res1[0].reason.find("all-or-nothing") != std::string::npos);
    assert(res1[1].reason.find("unit quota") != std::string::npos);
    assert(c.holdings("B1") == 0 && b.spent().isZero());
    assert(b.usageFor(ResourceCategory::Book).units == 0);
    assert(acq.history().size() == 2 && acq.totalSpent().isZero());

    // An unknown resource also stops the whole batch.
    const auto res2 = acq.processBatch({{"B1", 1}, {"nope", 1}}, BatchMode::AllOrNothing);
    assert(!res2[0].approved && !res2[1].approved);
    assert(res2[1].reason == "resource not found: nope");
    assert(c.holdings("B1") == 0 && b.spent().isZero());

    // A batch that fits is bought in full.
    const auto res3 = acq.processBatch({{"B1", 2}, {"B2", 3}}, BatchMode::AllOrNothing);
    assert(res3[0].approved && res3[1].approved);
    assert(c.holdings("B1") == 2 && c.holdings("B2") == 3);
    assert(b.spent() == Money::of(500));

    // An empty batch is fine.
    assert(acq.processBatch({}, BatchMode::AllOrNothing).empty());

    // The default mode is unchanged: each request is judged on its own.
    Budget b2(Money::of(1000));
    b2.setQuota(ResourceCategory::Book, {5, Money::of(1000)});
    AcquisitionManager acq2(c, b2);
    const auto res4 = acq2.processBatch({{"B1", 3}, {"B1", 4}});
    assert(res4[0].approved && !res4[1].approved);
    assert(b2.spent() == Money::of(300));

    // Works with department budgets too.
    DepartmentBudgets depts;
    depts.add("Physics", Money::of(500));
    AcquisitionManager acq3(c, depts);
    const auto res5 = acq3.processBatch({{"B1", 1, "Physics"}, {"B1", 1, "Chemistry"}},
                                        BatchMode::AllOrNothing);
    assert(!res5[0].approved && !res5[1].approved);
    assert(res5[1].reason == "unknown department: Chemistry");
    assert(depts.get("Physics").spent().isZero());
}
static void testVendors() {
    Catalog c;
    c.emplace<Book>("B1", "One", std::vector<std::string>{"A"}, "i1", "P", 2020,
                    Money::of(100));
    c.emplace<Book>("B2", "Two", std::vector<std::string>{"A"}, "i2", "P", 2020,
                    Money::of(100));
    c.emplace<Book>("B3", "Three", std::vector<std::string>{"A"}, "i3", "P", 2020,
                    Money::of(100));
    c.emplace<ElectronicResource>("R1", "DB", "P", 2026, Money::of(10), "url",
                                  LicenseModel::AnnualSubscription, Money::of(50));

    VendorList vendors;
    assert(!vendors.hasOffers("B1") && vendors.cheapest("B1") == nullptr);
    vendors.addOffer("B1", "VendorA", Money::of(90));
    vendors.addOffer("B1", "VendorB", Money::of(80));
    vendors.addOffer("B1", "VendorC", Money::of(95));
    assert(vendors.offers("B1").size() == 3);
    assert(vendors.cheapest("B1")->vendor == "VendorB");
    assert(vendors.cheapest("B1")->unitPrice == Money::of(80));

    // A tie goes to the vendor added first; adding a vendor again updates its price.
    vendors.addOffer("B2", "First", Money::of(70));
    vendors.addOffer("B2", "Second", Money::of(70));
    assert(vendors.cheapest("B2")->vendor == "First");
    vendors.addOffer("B2", "Second", Money::of(60));
    assert(vendors.offers("B2").size() == 2);
    assert(vendors.cheapest("B2")->vendor == "Second");
    vendors.addOffer("R1", "VendorX", Money::of(8));
    vendors.addOffer("R1", "VendorY", Money::of(6));
    assert(throwsType<std::invalid_argument>([&] { vendors.addOffer("B1", "", Money::of(1)); }));
    assert(throwsType<std::invalid_argument>(
        [&] { vendors.addOffer("B1", "V", Money::fromMinor(-1)); }));

    Budget b(Money::of(10000));
    b.setQuota(ResourceCategory::Book, {20, Money::of(250)});
    AcquisitionManager acq(c, b);
    acq.setVendors(vendors);

    // Quotes and purchases use the cheapest vendor's price, not the list price.
    assert(acq.quote("B1", 3) == Money::of(240));
    assert(acq.quote("B1", 12) == Money::of(864));  // 12 x 80 with the 10% bulk discount
    const PurchaseRecord r1 = acq.purchase("B1", 3);  // 240 fits the 250 quota (3 x 100 would not)
    assert(r1.approved && r1.vendor == "VendorB" && r1.cost == Money::of(240));
    assert(c.get("B1").unitPrice() == Money::of(100));  // the list price is unchanged
    assert(c.holdings("B1") == 3 && b.spent() == Money::of(240));

    // A resource with no offers is bought at its list price, with no vendor.
    b.setQuota(ResourceCategory::Book, {20, Money::of(1000)});
    const PurchaseRecord r2 = acq.purchase("B3", 1);
    assert(r2.vendor.empty() && r2.cost == Money::of(100));

    // Electronic resources: platform fee plus seats at the cheapest seat price.
    const PurchaseRecord r3 = acq.purchase("R1", 5);
    assert(r3.vendor == "VendorY" && r3.cost == Money::of(80));  // 50 + 5 x 6

    // Batches record the vendor too.
    const auto res = acq.processBatch({{"B1", 1}, {"B3", 1}});
    assert(res[0].approved && res[0].vendor == "VendorB");
    assert(res[1].approved && res[1].vendor.empty());

    // Cancelling keeps the vendor on the cancellation record and refunds its cost.
    const Money before = b.spent();
    const PurchaseRecord cr = acq.cancel(r1.orderNo);
    assert(cr.isCancellation && cr.vendor == "VendorB" && cr.cost == Money::of(240));
    assert(b.spent() == before - Money::of(240));

    std::ostringstream os;
    acq.printReport(os);
    assert(os.str().find("(vendor: VendorB)") != std::string::npos);

    // The manager reads the list, so a new, cheaper offer is used at once.
    vendors.addOffer("B1", "VendorD", Money::of(50));
    assert(acq.quote("B1", 2) == Money::of(100));

    // Without a vendor list the list price is used, as before.
    Budget b2(Money::of(10000));
    AcquisitionManager plain(c, b2);
    assert(plain.quote("B1", 3) == Money::of(300));
    assert(plain.purchase("B1", 1).vendor.empty());
}
static std::vector<std::string> idsOf(const std::vector<const Resource*>& found) {
    std::vector<std::string> ids;
    for (const Resource* r : found) ids.push_back(r->id());
    return ids;
}

// One resource of every kind, used by the search tests (and by the save/load tests).
static Catalog sampleCatalog() {
    Catalog c;
    c.emplace<Book>("B1", "Clean Code", std::vector<std::string>{"Robert Martin"},
                    "978-0-13-235088-4", "PH", 2008, Money::of(450));
    c.emplace<Book>("B2", "Design Patterns",
                    std::vector<std::string>{"Erich Gamma", "Richard Helm"},
                    "978-0-201-63361-0", "AW", 1994, Money::of(500), 2, Binding::Hardcover);
    c.emplace<EBook>("E1", "Refactoring",
                     std::vector<std::string>{"Martin Fowler", "Robert Martin"},
                     "9780134757599", "AW", 2018, Money::of(80), "https://e",
                     FileFormat::EPUB, true);
    c.emplace<Journal>("J1", "Comm ACM", "0001-0782", "ACM", 2026, Money::of(300), 12, 2);
    c.emplace<AudioBook>("A1", "Atomic Habits", "James Clear", "Avery", 2018,
                         Money::of(50), "https://a", 320);
    c.emplace<Thesis>("T1", "Deep | Learning \\ for\nVision", "IIIT Delhi", "PhD", "Dr. X",
                      2025);
    c.emplace<ElectronicResource>("R1", "IEEE", "IEEE", 2026, Money::of(150),
                                  "https://ieee", LicenseModel::Perpetual, Money::of(2000));
    c.addHoldings("B1", 4);
    c.addHoldings("E1", 5);
    c.addHoldings("J1", 2);
    c.addHoldings("T1", 1);
    return c;
}

static void testSearches() {
    const Catalog c = sampleCatalog();

    // By author: any author, case-insensitive, part of a name is enough.
    assert((idsOf(c.searchAuthor("martin")) == std::vector<std::string>{"B1", "E1"}));
    assert((idsOf(c.searchAuthor("MARTIN")) == std::vector<std::string>{"B1", "E1"}));
    assert((idsOf(c.searchAuthor("gamma")) == std::vector<std::string>{"B2"}));
    assert((idsOf(c.searchAuthor("Richard Helm")) == std::vector<std::string>{"B2"}));
    assert(c.searchAuthor("nobody").empty());
    // A narrator or a thesis supervisor is not an author.
    assert(c.searchAuthor("clear").empty());
    assert(c.searchAuthor("Dr. X").empty());

    // By ISBN / ISSN: exact, ignoring hyphens, spaces and case.
    assert((idsOf(c.searchStandardNumber("978-0-13-235088-4")) == std::vector<std::string>{"B1"}));
    assert((idsOf(c.searchStandardNumber("9780132350884")) == std::vector<std::string>{"B1"}));
    assert((idsOf(c.searchStandardNumber("978 0 13 235088 4")) == std::vector<std::string>{"B1"}));
    assert((idsOf(c.searchStandardNumber("9780134757599")) == std::vector<std::string>{"E1"}));
    assert((idsOf(c.searchStandardNumber("0001-0782")) == std::vector<std::string>{"J1"}));
    assert((idsOf(c.searchStandardNumber("00010782")) == std::vector<std::string>{"J1"}));
    assert(c.searchStandardNumber("123").empty());
    assert(c.searchStandardNumber("").empty());
    assert(c.searchStandardNumber("978-0-13").empty());  // exact match only, not a prefix

    // By a range of years, both ends included.
    assert((idsOf(c.searchYears(2018, 2018)) == std::vector<std::string>{"A1", "E1"}));
    assert((idsOf(c.searchYears(1990, 2010)) == std::vector<std::string>{"B1", "B2"}));
    assert((idsOf(c.searchYears(2025, 2026)) == std::vector<std::string>{"J1", "R1", "T1"}));
    assert(c.searchYears(2030, 2040).empty());
    assert(throwsType<std::invalid_argument>([&] { (void)c.searchYears(2000, 1990); }));
}
static void testSaveLoad() {
    const Catalog original = sampleCatalog();
    std::ostringstream out;
    saveCatalog(original, out);
    const std::string text = out.str();

    // The format: each line starts with the resource's type.
    assert(text.find("Book|B1|Clean Code|PH|2008|45000|4|1|Robert Martin|"
                     "978-0-13-235088-4|1|0\n") != std::string::npos);
    assert(text.find("\nJournal|J1|") != std::string::npos);
    assert(text.find("\nEBook|E1|") != std::string::npos);
    assert(text.find("\nAudioBook|A1|") != std::string::npos);
    assert(text.find("\nThesis|T1|") != std::string::npos);
    assert(text.find("\nElectronicResource|R1|") != std::string::npos);
    assert(text.find("Deep \\| Learning \\\\ for\\nVision") != std::string::npos);
    std::size_t lines = 0;
    for (char ch : text)
        if (ch == '\n') ++lines;
    assert(lines == 8);  // the header and 7 resources; the newline in a title is escaped

    // Loading builds an object of the same derived class, with the same data.
    std::istringstream in(text);
    const Catalog loaded = loadCatalog(in);
    assert(loaded.size() == original.size());
    for (const Resource* r : original.all()) {
        const Resource& copy = loaded.get(r->id());
        assert(typeid(copy) == typeid(*r));  // exactly the same class
        assert(copy.category() == r->category());
        assert(copy.title() == r->title() && copy.publisher() == r->publisher());
        assert(copy.year() == r->year() && copy.unitPrice() == r->unitPrice());
        assert(loaded.holdings(r->id()) == original.holdings(r->id()));
    }

    // The fields that belong to each derived class.
    const auto* b2 = dynamic_cast<const Book*>(&loaded.get("B2"));
    assert(b2 && b2->authors().size() == 2 && b2->authors()[1] == "Richard Helm");
    assert(b2->isbn() == "978-0-201-63361-0" && b2->edition() == 2);
    assert(b2->binding() == Binding::Hardcover);
    assert(b2->costFor(1) == Money::of(600));  // the hardcover surcharge still applies

    const auto* e1 = dynamic_cast<const EBook*>(&loaded.get("E1"));
    assert(e1 && e1->authors().size() == 2 && e1->isbn() == "9780134757599");
    assert(e1->format() == FileFormat::EPUB && e1->drmProtected());
    assert(e1->accessUrl() == "https://e");

    const auto* j1 = dynamic_cast<const Journal*>(&loaded.get("J1"));
    assert(j1 && j1->issn() == "0001-0782" && j1->issuesPerYear() == 12);
    assert(j1->subscriptionYears() == 2);

    const auto* a1 = dynamic_cast<const AudioBook*>(&loaded.get("A1"));
    assert(a1 && a1->narrator() == "James Clear" && a1->durationMinutes() == 320);

    const auto* t1 = dynamic_cast<const Thesis*>(&loaded.get("T1"));
    assert(t1 && t1->title() == "Deep | Learning \\ for\nVision");  // special characters survive
    assert(t1->university() == "IIIT Delhi" && t1->degree() == "PhD");
    assert(t1->supervisor() == "Dr. X");

    const auto* r1 = dynamic_cast<const ElectronicResource*>(&loaded.get("R1"));
    assert(r1 && r1->license() == LicenseModel::Perpetual);
    assert(r1->platformFee() == Money::of(2000));

    // Saving the loaded catalogue gives the same file, and searches still work.
    std::ostringstream again;
    saveCatalog(loaded, again);
    assert(again.str() == text);
    assert((idsOf(loaded.searchAuthor("martin")) == std::vector<std::string>{"B1", "E1"}));

    // To and from a real file.
    const std::string path = "bookmgmt_test_catalog.tmp";
    saveCatalog(original, path);
    const Catalog fromFile = loadCatalog(path);
    assert(fromFile.size() == original.size() && fromFile.holdings("E1") == 5);
    std::remove(path.c_str());
    assert(throwsType<CatalogFormatError>([&] { (void)loadCatalog(path); }));  // gone now
    assert(throwsType<std::runtime_error>(
        [&] { saveCatalog(original, "/nonexistent-dir/x.txt"); }));

    // Bad input is reported with CatalogFormatError.
    auto loads = [](const std::string& s) {
        std::istringstream is(s);
        (void)loadCatalog(is);
    };
    assert(throwsType<CatalogFormatError>([&] { loads("Spaceship|X1|t|p|2020|100|0\n"); }));
    assert(throwsType<CatalogFormatError>([&] { loads("Thesis|T|t|u|2020|0|0|PhD\n"); }));  // too few
    assert(throwsType<CatalogFormatError>([&] { loads("Thesis|T|t|u|abc|0|0|PhD|Dr\n"); }));  // year
    assert(throwsType<CatalogFormatError>([&] { loads("Thesis|T|t|u|2020|0|0|PhD|Dr|x\n"); }));  // extra
    assert(throwsType<CatalogFormatError>([&] { loads("Thesis|T|t|u|2020|-5|0|PhD|Dr\n"); }));  // price
    assert(throwsType<CatalogFormatError>([&] { loads("Thesis|T|t|u|2020|0|-1|PhD|Dr\n"); }));  // holdings
    assert(throwsType<CatalogFormatError>([&] { loads("Book|B|t|p|2020|100|0|1|A|i|1|7\n"); }));  // binding
    assert(throwsType<CatalogFormatError>([&] {
        loads("Thesis|T|t|u|2020|0|0|PhD|Dr\nThesis|T|t|u|2020|0|0|PhD|Dr\n");  // same id twice
    }));

    // Comments and blank lines are skipped; an empty file is an empty catalogue.
    std::istringstream commented("# comment\n\nThesis|T|t|u|2020|0|0|PhD|Dr\n");
    assert(loadCatalog(commented).size() == 1);
    std::istringstream empty("");
    assert(loadCatalog(empty).empty());
}
static void testLending() {
    Catalog c;
    c.emplace<Book>("B1", "Book", std::vector<std::string>{"A"}, "i", "P", 2020,
                    Money::of(100));
    c.emplace<ElectronicResource>("R1", "DB", "P", 2026, Money::of(10), "url");
    c.addHoldings("B1", 2);
    c.addHoldings("R1", 3);
    LendingDesk desk(c);

    // Print copies: no more loans than copies held.
    desk.borrow("asha", "B1");
    desk.borrow("ravi", "B1");
    assert(c.onLoan("B1") == 2 && c.available("B1") == 0);
    assert(throwsType<NotAvailableError>([&] { desk.borrow("mira", "B1"); }));
    assert(desk.hasOut("asha", "B1") && !desk.hasOut("mira", "B1"));
    desk.giveBack("asha", "B1");
    assert(c.onLoan("B1") == 1 && c.available("B1") == 1);
    desk.borrow("mira", "B1");  // the returned copy goes out again
    assert((desk.patronsOf("B1") == std::vector<std::string>{"mira", "ravi"}));

    // Mistakes are refused and change nothing.
    assert(throwsType<LendingError>([&] { desk.borrow("ravi", "B1"); }));       // already has it
    assert(throwsType<LendingError>([&] { desk.giveBack("asha", "B1"); }));     // not borrowed
    assert(throwsType<LendingError>([&] { desk.openSession("asha", "B1"); }));  // a print item
    assert(throwsType<LendingError>([&] { desk.borrow("asha", "R1"); }));       // electronic
    assert(throwsType<NotFoundError>([&] { desk.borrow("asha", "nope"); }));
    assert(throwsType<std::invalid_argument>([&] { desk.borrow("", "B1"); }));
    assert(c.onLoan("B1") == 2);

    // Electronic resources: sessions are limited by the seats licensed.
    desk.openSession("asha", "R1");
    desk.openSession("ravi", "R1");
    desk.openSession("mira", "R1");
    assert(c.available("R1") == 0);
    assert(throwsType<NotAvailableError>([&] { desk.openSession("zoya", "R1"); }));
    assert(throwsType<LendingError>([&] { desk.openSession("asha", "R1"); }));  // already open
    desk.closeSession("ravi", "R1");
    assert(c.available("R1") == 1);
    desk.openSession("zoya", "R1");
    assert(throwsType<LendingError>([&] { desk.closeSession("ravi", "R1"); }));  // not open
    assert((desk.itemsOf("asha") == std::vector<std::string>{"R1"}));
    assert((desk.itemsOf("mira") == std::vector<std::string>{"B1", "R1"}));

    // Holdings cannot drop below what is out, and an item that is out cannot be removed.
    assert(throwsType<std::invalid_argument>([&] { c.addHoldings("B1", -1); }));  // 2 held, 2 out
    assert(throwsType<LendingError>([&] { c.remove("B1"); }));
    c.addHoldings("B1", 1);  // another copy bought: one is free again
    assert(c.available("B1") == 1);
    desk.borrow("zoya", "B1");
    assert(throwsType<NotFoundError>([&] { (void)c.onLoan("nope"); }));

    // Cancelling an order cannot take away copies that are out.
    Catalog c2;
    c2.emplace<Book>("B2", "Two", std::vector<std::string>{"A"}, "i2", "P", 2020,
                     Money::of(100));
    Budget b(Money::of(1000));
    AcquisitionManager acq(c2, b);
    LendingDesk desk2(c2);
    const int order = acq.purchase("B2", 2).orderNo;
    desk2.borrow("asha", "B2");
    assert(throwsType<OrderNotCancellableError>([&] { (void)acq.cancel(order); }));
    assert(c2.holdings("B2") == 2 && b.spent() == Money::of(200));  // nothing changed
    desk2.giveBack("asha", "B2");
    acq.cancel(order);
    assert(c2.holdings("B2") == 0 && b.spent().isZero());
}
static void testCurrency() {
    // The default currency is INR, so everything created without one still works.
    assert(Money::of(10).currency() == "INR");
    assert(Money().currency() == "INR");
    assert(Money::fromMinor(1050).currency() == "INR");
    assert(Money::of(10) == Money::of(10, 0, "INR"));
    assert(Money::of(10) == Money::of(10, 0, "inr"));  // lower case is accepted
    const Money usd = Money::of(12, 50, "USD");
    const Money eur = Money::of(12, 50, "EUR");
    assert(usd.currency() == "USD" && usd.minorUnits() == 1250);
    assert(Money::fromMinor(500, "usd") == Money::of(5, 0, "USD"));
    assert(usd.sameCurrency(Money::of(1, 0, "USD")) && !usd.sameCurrency(eur));

    // In the same currency, arithmetic and comparisons work and keep the currency.
    assert(usd + Money::of(0, 50, "USD") == Money::of(13, 0, "USD"));
    assert((usd - Money::of(2, 50, "USD")).currency() == "USD");
    assert(usd * 3 == Money::of(37, 50, "USD") && (usd * 3).currency() == "USD");
    assert(usd.scaled(1, 2) == Money::of(6, 25, "USD"));
    Money total = Money::of(0, 0, "USD");
    total += usd;
    total += usd;
    assert(total == Money::of(25, 0, "USD"));
    assert(usd < Money::of(13, 0, "USD") && usd <= usd && usd >= usd);
    assert(usd > Money::of(1, 0, "USD") && usd != Money::of(1, 0, "USD"));

    // Different currencies: every add, subtract and comparison throws.
    assert(throwsType<CurrencyMismatchError>([&] { (void)(usd + eur); }));
    assert(throwsType<CurrencyMismatchError>([&] { (void)(usd - eur); }));
    assert(throwsType<CurrencyMismatchError>([&] { Money m = usd; m += eur; }));
    assert(throwsType<CurrencyMismatchError>([&] { Money m = usd; m -= eur; }));
    assert(throwsType<CurrencyMismatchError>([&] { (void)(usd == eur); }));
    assert(throwsType<CurrencyMismatchError>([&] { (void)(usd != eur); }));
    assert(throwsType<CurrencyMismatchError>([&] { (void)(usd < eur); }));
    assert(throwsType<CurrencyMismatchError>([&] { (void)(usd <= eur); }));
    assert(throwsType<CurrencyMismatchError>([&] { (void)(usd > eur); }));
    assert(throwsType<CurrencyMismatchError>([&] { (void)(usd >= eur); }));
    assert(throwsType<CurrencyMismatchError>([&] { (void)(Money::of(5) + usd); }));  // INR + USD
    assert(throwsType<CurrencyMismatchError>([&] { (void)(Money() == usd); }));
    std::string message;
    try {
        (void)(usd + eur);
    } catch (const CurrencyMismatchError& e) {
        message = e.what();
    }
    assert(message.find("USD") != std::string::npos && message.find("EUR") != std::string::npos);
    Money keep = usd;
    try {
        keep += eur;
    } catch (const CurrencyMismatchError&) {
    }
    assert(keep == usd);  // a refused operation changes nothing

    // Invalid currency codes.
    assert(throwsType<std::invalid_argument>([&] { (void)Money::of(1, 0, "US"); }));
    assert(throwsType<std::invalid_argument>([&] { (void)Money::of(1, 0, "USDX"); }));
    assert(throwsType<std::invalid_argument>([&] { (void)Money::of(1, 0, "U$D"); }));
    assert(throwsType<std::invalid_argument>([&] { (void)Money::fromMinor(1, ""); }));

    // Printing: INR looks as before; another currency shows its code.
    assert(Money::of(5, 25).toString() == "5.25");
    assert(usd.toString() == "12.50 USD");
    assert(Money::of(-3, 5, "EUR").toString() == "-3.05 EUR");
    std::ostringstream os;
    os << usd << " / " << Money::of(3);
    assert(os.str() == "12.50 USD / 3.00");

    // Costs keep the currency of the price, and an amount in another currency
    // cannot be checked against an INR budget.
    Book usdBook("U1", "T", std::vector<std::string>{"A"}, "i", "P", 2020,
                 Money::of(10, 0, "USD"));
    assert(usdBook.costFor(2) == Money::of(20, 0, "USD"));
    assert(usdBook.costFor(12) == Money::of(108, 0, "USD"));  // 10% bulk discount, still USD
    Budget budget(Money::of(1000));
    assert(throwsType<CurrencyMismatchError>(
        [&] { (void)budget.check(ResourceCategory::Book, 1, usd); }));
}
int main() {
    testMoney();
    testResourcesAndCost();
    testCatalog();
    testBudget();
    testAcquisition();
    testJournal();
    testEBook();
    testAudioBookAndThesis();
    testHardcoverPricing();
    testBulkDiscounts();
    testTaxes();
    testTitleLimit();
    testCancellation();
    testDepartments();
    testQuotaWarnings();
    testRollover();
    testAllOrNothingBatch();
    testVendors();
    testSearches();
    testSaveLoad();
    testLending();
    testCurrency();
    std::cout << "All tests passed\n";
    return 0;
}