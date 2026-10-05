# ANSWERS.md — OOPD Assignment 2 (BookManagement library)

Name: Ishwaani Batra  
Roll no.: MT26166

## Questions attempted

All 16 questions (Q1–Q16) are attempted. Part C also had an item whose first
half is cut off in the PDF ("... category past 80% of its unit or spend
quota"); I read it as a warning when a category passes 80% of a quota and
implemented that together with Q10.

Every question has tests in `tests/test_main.cpp` and a section in
`examples/demo.cpp`. The existing tests still pass and the code compiles with no
warnings under `-Wall -Wextra -Wpedantic`. Existing public behaviour was not
changed: everything was added on top of the existing classes.

Build and run:

    cmake -S . -B build && cmake --build build
    ./build/bookmgmt_tests
    ./build/demo

## Design decisions and written answers

**Q1 Journal.** `Journal` derives from `Resource` and adds ISSN, issues per year
and subscription years. `costFor(copies) = unitPrice × copies × subscriptionYears`.

**Q2 EBook.** `EBook` derives from `ElectronicResource` (an e-book is licensed
per seat, so the seat pricing is inherited unchanged).
*Duplication answer:* `Book` and `EBook` now duplicate the authors and ISBN
fields, their accessors and the code that prints them. Inheritance cannot remove
this, because `EBook` already has a base class and a second base (multiple
inheritance with a virtual base) is more complex than needed. Better: move the
shared data into a small class (e.g. `BookMetadata {authors, isbn, print()}`) and
hold one by composition in both `Book` and `EBook`.

**Q3 AudioBook and Thesis.** `AudioBook` derives from `ElectronicResource`: it is
accessed online and licensed per concurrent listener ("seat"), so it needs the
access URL, licence model, platform fee and seat-based cost. Only the narrator and
duration are new. `Thesis` derives from `Resource` directly: it is a print-style
item with no seats or platform fee (so not `ElectronicResource`) and no ISBN or
edition (so not `Book`); the default `costFor` is right, and the price defaults to
zero. The university is stored as the publisher.

**Q4 Hardcover.** `Book::costFor` adds 20% for hardcovers (using `Money::scaled`,
which rounds half away from zero), before any bulk discount.

**Q5 Bulk discounts.** Print items get 10% off large orders through one shared
helper (`Resource::applyPrintBulkDiscount`), so `Book` and `Journal` behave the
same way. For electronic resources the first 50 seats cost the full price and
seats after that cost half price; the platform fee is added once.

**Q6 Taxes.** `TaxPolicy` holds separate rates for print and electronic items, in
basis points (so there are no floating-point rates). `AcquisitionManager` splits
every price into pre-tax, tax and total. Quotas and the budget are checked against
the post-tax total, and reports show pre-tax, tax and post-tax totals.

**Q7 Title limit.** `Quota::maxTitles` is optional. A title is counted once per
category by resource id, however many copies are bought. A title stops counting
only when all of its units have been cancelled.

**Q8 Cancellation.** `cancel(orderNo)` refunds the budget and quota usage, removes
the copies or seats from the holdings, keeps the original record and adds a
separate cancellation record. Errors: `OrderNotFoundError`,
`OrderNotCancellableError` (rejected order, cancellation record, already
cancelled, or copies currently on loan). A refused cancellation changes nothing.

**Q9 Departments.** `DepartmentBudgets` holds one `Budget` (with its own quotas)
per department. `PurchaseRequest` and `PurchaseRecord` carry a `department`.
Holdings stay library-wide in the `Catalog`; money and quotas are per department.
An unknown department is rejected (`UnknownDepartmentError`, or a rejected record in
a batch). Cancelling refunds the department that was charged.

**Q10 Year-end rollover and the 80% warning.** `Budget::nextYear(carryPercent,
allocation)` returns a new budget: the quotas are copied, usage starts at zero, and
the total is the allocation (default: this year's total) plus `carryPercent`% of
the unspent amount (0–100, rounded half away from zero). The PDF does not say what
the base allocation is, so I made it this year's total by default and
configurable. `Budget::warningFor(category)` returns a message once units or spend
are *past* 80% of a quota (exactly 80% is not past); approved orders carry it and
the report prints it.

**Q11 All-or-nothing batches.** `processBatch(requests, BatchMode::AllOrNothing)`
first does a dry run on copies of the budgets, because earlier requests use up
quota that later ones need. If any request would be rejected, every request is
recorded as rejected and nothing is bought. Otherwise the normal path runs. The
default mode (`Independent`) is unchanged.

**Q12 Vendors.** `VendorList` stores each vendor's price per resource. With a list
set on the manager, every quote and purchase uses the cheapest vendor (the first
added wins a tie), and the vendor is stored in the order record and shown in the
report. Choosing by unit price also gives the lowest total, because every cost rule
is non-decreasing in the unit price. To reuse the real cost rules
(hardcover, bulk discount, platform fee), `Resource::costAtUnitPrice` prices the
resource temporarily at the vendor's price and restores it afterwards. Vendor price replaces the catalogue price when offers exist (the catalogue price is the fallback); discounts and surcharges apply to the vendor price, and tax (Q6) is added on top.

**Q13 Searches and save/load.** `Resource` has two virtual functions,
`authorNames()` and `standardNumber()` (ISBN or ISSN), so the `Catalog` searches
treat every class the same way. Author search is a case-insensitive part-of-name
match; ISBN/ISSN search is exact but ignores hyphens, spaces and case; year search
is inclusive. A thesis (supervisor) and an audiobook (narrator) have no author, so
author search covers books and e-books only.
Save/load: one resource per line, `TYPE|id|title|publisher|year|price|holdings|...`,
with backslash escaping of `|`, `\` and line breaks. Loading builds an object of
the right derived class from the type field. Errors are `CatalogFormatError` with
the line number, and loading returns a catalogue only if the whole file is valid.
Writing uses the category tag with a safe cast instead of adding a `save()` method
to every class.

**Q14 Lending.** `LendingDesk` tracks who has what; the `Catalog` keeps the number
of copies out or seats in use, and an item can be lent only while that number is
below its holdings. A patron has at most one copy or session of a resource.
Borrowing an electronic resource (or opening a session on a print item) is refused.
Holdings cannot drop below what is out, an item that is out cannot be removed, and
an order whose copies are out cannot be cancelled.

**Q15 Currency.** `Money` has a 3-letter currency code, INR by default, stored as a
packed number so `Money` stays small and `constexpr`. Adding, subtracting or
comparing different currencies throws `CurrencyMismatchError` before anything
changes. There is no conversion. The rest of the library (budgets, quotas, the
catalogue file) works in the default currency, and mixing currencies there throws
instead of silently adding wrong numbers. The catalogue file does not store the
currency.

**Q16 Test macros.** The old `CHECK`-style macros were replaced with `assert`,
keeping their meanings. `#undef NDEBUG` is placed before `<cassert>` so the asserts
also run in a Release build.

## Known limitations

- One currency per budget and per catalogue file (see Q15).
- Author search cannot find audiobooks or theses (see Q13).
- Vendor lists are not saved in the catalogue file.