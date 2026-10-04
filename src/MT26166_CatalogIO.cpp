// MT26166 Ishwaani Batra
#include "bookmgmt/MT26166_CatalogIO.h"

#include <fstream>
#include <istream>
#include <limits>
#include <memory>
#include <ostream>
#include <stdexcept>
#include <vector>

#include "bookmgmt/Book.h"
#include "bookmgmt/ElectronicResource.h"
#include "bookmgmt/MT26166_AudioBook.h"
#include "bookmgmt/MT26166_EBook.h"
#include "bookmgmt/MT26166_Journal.h"
#include "bookmgmt/MT26166_Thesis.h"

namespace bookmgmt {

namespace {

// ---------------------------------------------------------------- writing

// Puts a backslash in front of the characters that would break the format.
std::string escape(const std::string& s) {
    std::string out;
    for (char ch : s) {
        switch (ch) {
            case '\\': out += "\\\\"; break;
            case '|': out += "\\|"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            default: out += ch;
        }
    }
    return out;
}

std::string num(long long n) { return std::to_string(n); }

// The fields of one resource's line, starting with its type.
std::vector<std::string> fieldsOf(const Resource& r, int holdings) {
    std::vector<std::string> f = {categoryName(r.category()),
                                  r.id(),
                                  r.title(),
                                  r.publisher(),
                                  num(r.year()),
                                  num(r.unitPrice().minorUnits()),
                                  num(holdings)};
    auto addAuthors = [&f](const std::vector<std::string>& authors) {
        f.push_back(num(static_cast<long long>(authors.size())));
        for (const std::string& a : authors) f.push_back(a);
    };
    auto addElectronic = [&f](const ElectronicResource& e) {
        f.push_back(e.accessUrl());
        f.push_back(num(static_cast<int>(e.license())));
        f.push_back(num(e.platformFee().minorUnits()));
    };

    // category() identifies the exact class, so these casts are safe.
    switch (r.category()) {
        case ResourceCategory::Book: {
            const auto& b = static_cast<const Book&>(r);
            addAuthors(b.authors());
            f.push_back(b.isbn());
            f.push_back(num(b.edition()));
            f.push_back(num(static_cast<int>(b.binding())));
            break;
        }
        case ResourceCategory::ElectronicResource:
            addElectronic(static_cast<const ElectronicResource&>(r));
            break;
        case ResourceCategory::Journal: {
            const auto& j = static_cast<const Journal&>(r);
            f.push_back(j.issn());
            f.push_back(num(j.issuesPerYear()));
            f.push_back(num(j.subscriptionYears()));
            break;
        }
        case ResourceCategory::EBook: {
            const auto& e = static_cast<const EBook&>(r);
            addAuthors(e.authors());
            f.push_back(e.isbn());
            addElectronic(e);
            f.push_back(num(static_cast<int>(e.format())));
            f.push_back(num(e.drmProtected() ? 1 : 0));
            break;
        }
        case ResourceCategory::AudioBook: {
            const auto& a = static_cast<const AudioBook&>(r);
            f.push_back(a.narrator());
            addElectronic(a);
            f.push_back(num(a.durationMinutes()));
            break;
        }
        case ResourceCategory::Thesis: {
            const auto& t = static_cast<const Thesis&>(r);
            f.push_back(t.degree());
            f.push_back(t.supervisor());
            break;
        }
    }
    return f;
}

void writeLine(std::ostream& os, const std::vector<std::string>& fields) {
    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (i > 0) os << '|';
        os << escape(fields[i]);
    }
    os << '\n';
}

// ---------------------------------------------------------------- reading

// Splits a line at every '|' that is not escaped, and removes the escapes.
std::vector<std::string> splitFields(const std::string& line) {
    std::vector<std::string> fields(1);
    for (std::size_t i = 0; i < line.size(); ++i) {
        const char ch = line[i];
        if (ch == '|') {
            fields.emplace_back();
        } else if (ch == '\\' && i + 1 < line.size()) {
            const char next = line[++i];
            fields.back() += next == 'n' ? '\n' : next == 'r' ? '\r' : next;
        } else {
            fields.back() += ch;
        }
    }
    return fields;
}

// Hands out the fields of one line one at a time, checking each as it goes.
class FieldReader {
public:
    FieldReader(std::vector<std::string> fields, std::size_t lineNo)
        : fields_(std::move(fields)), lineNo_(lineNo) {}

    [[noreturn]] void fail(const std::string& message) const {
        throw CatalogFormatError("catalog line " + std::to_string(lineNo_) + ": " + message);
    }

    const std::string& text(const char* what) {
        if (next_ >= fields_.size()) fail(std::string("missing field: ") + what);
        return fields_[next_++];
    }

    long long integer(const char* what) {
        const std::string& s = text(what);
        std::size_t used = 0;
        long long value = 0;
        try {
            value = std::stoll(s, &used);
        } catch (const std::exception&) {
            used = 0;
        }
        if (s.empty() || used != s.size())
            fail(std::string("not a number for ") + what + ": '" + s + "'");
        return value;
    }

    int count(const char* what) {
        const long long v = integer(what);
        if (v < std::numeric_limits<int>::min() || v > std::numeric_limits<int>::max())
            fail(std::string("number out of range for ") + what);
        return static_cast<int>(v);
    }

    Money money(const char* what) { return Money::fromMinor(integer(what)); }

    bool boolean(const char* what) {
        const long long v = integer(what);
        if (v != 0 && v != 1) fail(std::string("expected 0 or 1 for ") + what);
        return v == 1;
    }

    // An enum stored as its number 0..maxValue.
    template <typename E>
    E enumValue(const char* what, int maxValue) {
        const long long v = integer(what);
        if (v < 0 || v > maxValue)
            fail(std::string("bad value for ") + what + ": " + std::to_string(v));
        return static_cast<E>(v);
    }

    void finish() const {
        if (next_ != fields_.size()) fail("too many fields");
    }

private:
    std::vector<std::string> fields_;
    std::size_t lineNo_;
    std::size_t next_ = 0;
};

std::vector<std::string> readAuthors(FieldReader& in) {
    const int n = in.count("author count");
    if (n < 0) in.fail("author count must not be negative");
    std::vector<std::string> authors;
    for (int i = 0; i < n; ++i) authors.push_back(in.text("author"));
    return authors;
}

// Reads the rest of a line (after the type) and builds the matching class.
std::unique_ptr<Resource> readResource(const std::string& type, FieldReader& in,
                                       int& holdings) {
    // Each value is read into a variable first: the order in which function
    // arguments are evaluated is not defined, but the order of the fields is.
    const std::string id = in.text("id");
    const std::string title = in.text("title");
    const std::string publisher = in.text("publisher");
    const int year = in.count("year");
    const Money price = in.money("unit price");
    holdings = in.count("holdings");
    if (holdings < 0) in.fail("holdings must not be negative");

    std::unique_ptr<Resource> r;
    if (type == "Book") {
        auto authors = readAuthors(in);
        const std::string isbn = in.text("isbn");
        const int edition = in.count("edition");
        const auto binding = in.enumValue<Binding>("binding", 1);
        r = std::make_unique<Book>(id, title, std::move(authors), isbn, publisher, year,
                                   price, edition, binding);
    } else if (type == "ElectronicResource") {
        const std::string url = in.text("access url");
        const auto license = in.enumValue<LicenseModel>("license", 1);
        const Money fee = in.money("platform fee");
        r = std::make_unique<ElectronicResource>(id, title, publisher, year, price, url,
                                                 license, fee);
    } else if (type == "Journal") {
        const std::string issn = in.text("issn");
        const int issues = in.count("issues per year");
        const int years = in.count("subscription years");
        r = std::make_unique<Journal>(id, title, issn, publisher, year, price, issues, years);
    } else if (type == "EBook") {
        auto authors = readAuthors(in);
        const std::string isbn = in.text("isbn");
        const std::string url = in.text("access url");
        const auto license = in.enumValue<LicenseModel>("license", 1);
        const Money fee = in.money("platform fee");
        const auto format = in.enumValue<FileFormat>("format", 2);
        const bool drm = in.boolean("drm flag");
        r = std::make_unique<EBook>(id, title, std::move(authors), isbn, publisher, year,
                                    price, url, format, drm, license, fee);
    } else if (type == "AudioBook") {
        const std::string narrator = in.text("narrator");
        const std::string url = in.text("access url");
        const auto license = in.enumValue<LicenseModel>("license", 1);
        const Money fee = in.money("platform fee");
        const int minutes = in.count("duration");
        r = std::make_unique<AudioBook>(id, title, narrator, publisher, year, price, url,
                                        minutes, license, fee);
    } else if (type == "Thesis") {
        const std::string degree = in.text("degree");
        const std::string supervisor = in.text("supervisor");
        r = std::make_unique<Thesis>(id, title, publisher, degree, supervisor, year, price);
    } else {
        in.fail("unknown resource type: " + type);
    }
    in.finish();
    return r;
}

}  // namespace

void saveCatalog(const Catalog& catalog, std::ostream& os) {
    os << "# bookmgmt catalog v1\n";
    for (const Resource* r : catalog.all())
        writeLine(os, fieldsOf(*r, catalog.holdings(r->id())));
}

void saveCatalog(const Catalog& catalog, const std::string& path) {
    std::ofstream out(path);
    if (!out) throw std::runtime_error("cannot open file for writing: " + path);
    saveCatalog(catalog, out);
    out.flush();
    if (!out) throw std::runtime_error("error while writing file: " + path);
}

Catalog loadCatalog(std::istream& is) {
    Catalog catalog;
    std::string line;
    std::size_t lineNo = 0;
    while (std::getline(is, line)) {
        ++lineNo;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        FieldReader in(splitFields(line), lineNo);
        try {
            const std::string type = in.text("type");
            int holdings = 0;
            std::unique_ptr<Resource> r = readResource(type, in, holdings);
            const std::string id = r->id();
            catalog.add(std::move(r));  // DuplicateIdError for a repeated id
            if (holdings > 0) catalog.addHoldings(id, holdings);
        } catch (const CatalogFormatError&) {
            throw;
        } catch (const std::exception& e) {  // e.g. a constructor rejecting a value
            throw CatalogFormatError("catalog line " + std::to_string(lineNo) + ": " +
                                     e.what());
        }
    }
    return catalog;
}

Catalog loadCatalog(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw CatalogFormatError("cannot open file for reading: " + path);
    return loadCatalog(in);
}

}  // namespace bookmgmt