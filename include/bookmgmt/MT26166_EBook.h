// MT26166 Ishwaani Batra
#pragma once

#include <string>
#include <vector>

#include "bookmgmt/ElectronicResource.h"

namespace bookmgmt {

enum class FileFormat { PDF, EPUB, HTML };

const char* fileFormatName(FileFormat f);

// An e-book: an online resource licensed per seat (ElectronicResource), with
// book-style metadata. Pricing is inherited unchanged: platformFee + unitPrice * seats.
//
// DESIGN NOTE (Q2): an e-book is also a kind of book. Book and EBook now
// duplicate: the authors and isbn fields, their accessors, and the code in
// printDetails() that prints them (joinAuthors). To avoid this we could pull the
// shared data into a small class, e.g. BookMetadata {authors, isbn, print()},
// and hold one by composition in both Book and EBook. Inheritance cannot solve
// it directly because EBook already has a base class (ElectronicResource), and
// sharing a second base (multiple inheritance, with a virtual base so Resource
// is not duplicated) is more complex than composition.
class EBook : public ElectronicResource {
public:
    EBook(std::string id, std::string title, std::vector<std::string> authors,
          std::string isbn, std::string publisher, int year, Money pricePerSeat,
          std::string accessUrl, FileFormat format, bool drmProtected,
          LicenseModel license = LicenseModel::AnnualSubscription,
          Money platformFee = Money{});

    const std::vector<std::string>& authors() const { return authors_; }
    const std::string& isbn() const { return isbn_; }
    FileFormat format() const { return format_; }
    bool drmProtected() const { return drmProtected_; }
    std::vector<std::string> authorNames() const override { return authors_; }
    std::string standardNumber() const override { return isbn_; }

    ResourceCategory category() const override { return ResourceCategory::EBook; }

protected:
    void printDetails(std::ostream& os) const override;

private:
    std::vector<std::string> authors_;
    std::string isbn_;
    FileFormat format_;
    bool drmProtected_;
};

}  // namespace bookmgmt
