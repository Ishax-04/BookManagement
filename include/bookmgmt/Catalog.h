#pragma once
// Catalog: owns every Resource, keyed by its id, and tracks copies/seats held.

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "bookmgmt/Resource.h"

namespace bookmgmt {

class Catalog {
public:
    // Takes ownership. Throws DuplicateIdError if the id is already present.
    Resource& add(std::unique_ptr<Resource> r);

    // Convenience: catalog.emplace<Book>(ctor args...)
    template <typename T, typename... Args>
    T& emplace(Args&&... args) {
        auto p = std::make_unique<T>(std::forward<Args>(args)...);
        T& ref = *p;
        add(std::move(p));
        return ref;
    }

    bool contains(const std::string& id) const;
    Resource* find(const std::string& id);              // nullptr if absent
    const Resource* find(const std::string& id) const;  // nullptr if absent
    Resource& get(const std::string& id);               // throws NotFoundError
    const Resource& get(const std::string& id) const;   // throws NotFoundError
    void remove(const std::string& id);                 // throws NotFoundError

    std::size_t size() const { return items_.size(); }
    bool empty() const { return items_.empty(); }

    // Holdings: number of copies (print) or seats (electronic) owned.
    int holdings(const std::string& id) const;
    void addHoldings(const std::string& id, int units);
    
    // Lending: how many copies are lent out / seats are in use. Normally used
    // through LendingDesk (MT26166_Lending.h).
    int onLoan(const std::string& id) const;  // throws NotFoundError
    int available(const std::string& id) const { return holdings(id) - onLoan(id); }
    void lend(const std::string& id);      // throws NotFoundError, NotAvailableError
    void takeBack(const std::string& id);  // throws NotFoundError, LendingError

    // Queries. Results are in id order and point into the catalog.
    std::vector<const Resource*> all() const;
    std::vector<const Resource*> byCategory(ResourceCategory c) const;
    std::vector<const Resource*> searchTitle(const std::string& text) const;  // case-insensitive
    // Author names, matched as case-insensitive text inside any author's name.
    // Only resources that have authors (books, e-books) can match.
    std::vector<const Resource*> searchAuthor(const std::string& text) const;
    // ISBN or ISSN, matched exactly but ignoring hyphens, spaces and case:
    // "978-0-13-235088-4" finds the same book as "9780132350884".
    std::vector<const Resource*> searchStandardNumber(const std::string& number) const;
    // Resources published in [fromYear, toYear], both included.
    // Throws std::invalid_argument if fromYear > toYear.
    std::vector<const Resource*> searchYears(int fromYear, int toYear) const;
    std::vector<const Resource*> where(
        const std::function<bool(const Resource&)>& pred) const;

private:
    struct Entry {
        std::unique_ptr<Resource> resource;
        int holdings = 0;
        int onLoan = 0;  // copies lent out / seats in use
    };
    std::map<std::string, Entry> items_;
};

}  // namespace bookmgmt
