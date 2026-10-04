#include "bookmgmt/Catalog.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

#include "bookmgmt/Exceptions.h"

namespace bookmgmt {

namespace {
std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return s;
}
}  // namespace

Resource& Catalog::add(std::unique_ptr<Resource> r) {
    if (!r) throw std::invalid_argument("cannot add a null resource");
    const std::string id = r->id();
    if (items_.count(id)) throw DuplicateIdError(id);
    Entry& e = items_[id];
    e.resource = std::move(r);
    return *e.resource;
}

bool Catalog::contains(const std::string& id) const { return items_.count(id) > 0; }

Resource* Catalog::find(const std::string& id) {
    auto it = items_.find(id);
    return it == items_.end() ? nullptr : it->second.resource.get();
}

const Resource* Catalog::find(const std::string& id) const {
    auto it = items_.find(id);
    return it == items_.end() ? nullptr : it->second.resource.get();
}

Resource& Catalog::get(const std::string& id) {
    if (Resource* r = find(id)) return *r;
    throw NotFoundError(id);
}

const Resource& Catalog::get(const std::string& id) const {
    if (const Resource* r = find(id)) return *r;
    throw NotFoundError(id);
}

void Catalog::remove(const std::string& id) {
    auto it = items_.find(id);
    if (it == items_.end()) throw NotFoundError(id);
    if (it->second.onLoan > 0) throw LendingError("cannot remove " + id + ": it is on loan");
    items_.erase(it);
}

int Catalog::holdings(const std::string& id) const {
    auto it = items_.find(id);
    if (it == items_.end()) throw NotFoundError(id);
    return it->second.holdings;
}

void Catalog::addHoldings(const std::string& id, int units) {
    auto it = items_.find(id);
    if (it == items_.end()) throw NotFoundError(id);
    if (it->second.holdings + units < 0)
        throw std::invalid_argument("holdings cannot become negative");
    if (it->second.holdings + units < it->second.onLoan)
        throw std::invalid_argument("holdings cannot drop below the number on loan");
    it->second.holdings += units;
}

std::vector<const Resource*> Catalog::where(
    const std::function<bool(const Resource&)>& pred) const {
    std::vector<const Resource*> out;
    for (const auto& [id, entry] : items_)
        if (pred(*entry.resource)) out.push_back(entry.resource.get());
    return out;
}

std::vector<const Resource*> Catalog::all() const {
    return where([](const Resource&) { return true; });
}

std::vector<const Resource*> Catalog::byCategory(ResourceCategory c) const {
    return where([c](const Resource& r) { return r.category() == c; });
}

std::vector<const Resource*> Catalog::searchTitle(const std::string& text) const {
    const std::string needle = lower(text);
    return where([&needle](const Resource& r) {
        return lower(r.title()).find(needle) != std::string::npos;
    });
}
std::vector<const Resource*> Catalog::searchAuthor(const std::string& text) const {
    const std::string needle = lower(text);
    return where([&needle](const Resource& r) {
        for (const std::string& author : r.authorNames())
            if (lower(author).find(needle) != std::string::npos) return true;
        return false;
    });
}

std::vector<const Resource*> Catalog::searchStandardNumber(const std::string& number) const {
    // Compare without hyphens or spaces, in upper case (an ISSN may end in X).
    auto normalise = [](const std::string& s) {
        std::string out;
        for (unsigned char ch : s)
            if (ch != '-' && !std::isspace(ch)) out += static_cast<char>(std::toupper(ch));
        return out;
    };
    const std::string wanted = normalise(number);
    return where([&](const Resource& r) {
        return !wanted.empty() && normalise(r.standardNumber()) == wanted;
    });
}

std::vector<const Resource*> Catalog::searchYears(int fromYear, int toYear) const {
    if (fromYear > toYear) throw std::invalid_argument("year range is empty: from > to");
    return where([fromYear, toYear](const Resource& r) {
        return r.year() >= fromYear && r.year() <= toYear;
    });
}
int Catalog::onLoan(const std::string& id) const {
    auto it = items_.find(id);
    if (it == items_.end()) throw NotFoundError(id);
    return it->second.onLoan;
}

void Catalog::lend(const std::string& id) {
    auto it = items_.find(id);
    if (it == items_.end()) throw NotFoundError(id);
    Entry& e = it->second;
    if (e.onLoan >= e.holdings)
        throw NotAvailableError(std::string(e.resource->isDigital() ? "no free seat" : "no copy available") +
                                " for " + id + " (" + std::to_string(e.holdings) + " held, " +
                                std::to_string(e.onLoan) + " in use)");
    ++e.onLoan;
}

void Catalog::takeBack(const std::string& id) {
    auto it = items_.find(id);
    if (it == items_.end()) throw NotFoundError(id);
    if (it->second.onLoan == 0) throw LendingError("nothing to take back for " + id);
    --it->second.onLoan;
}
}  // namespace bookmgmt
