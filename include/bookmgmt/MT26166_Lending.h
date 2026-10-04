// MT26166 Ishwaani Batra
#pragma once
// LendingDesk: patrons borrow and return print copies, and open and close
// sessions on electronic resources.
//
//  * A copy or seat is "in use" from the moment it is lent until it is returned
//    or the session is closed. The Catalog keeps the count, and a resource can be
//    lent only while the number in use is below its holdings (copies held,
//    or seats licensed for an electronic resource).
//  * A patron has at most one copy / session of a given resource at a time.

#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "bookmgmt/Catalog.h"
#include "bookmgmt/Exceptions.h"

namespace bookmgmt {

class LendingDesk {
public:
    explicit LendingDesk(Catalog& catalog) : catalog_(catalog) {}

    // Print items. Throw NotFoundError, LendingError (not a print item; already
    // borrowed / not borrowed by this patron), NotAvailableError (no copy free)
    // or std::invalid_argument (empty patron name). A failed call changes nothing.
    void borrow(const std::string& patron, const std::string& resourceId) {
        start(patron, resourceId, false);
    }
    void giveBack(const std::string& patron, const std::string& resourceId) {
        finish(patron, resourceId, false);
    }

    // Electronic resources: the same errors (NotAvailableError: all seats in use).
    void openSession(const std::string& patron, const std::string& resourceId) {
        start(patron, resourceId, true);
    }
    void closeSession(const std::string& patron, const std::string& resourceId) {
        finish(patron, resourceId, true);
    }

    bool hasOut(const std::string& patron, const std::string& resourceId) const {
        auto it = out_.find(resourceId);
        return it != out_.end() && it->second.count(patron) > 0;
    }

    // Who has the resource right now (sorted by name).
    std::vector<std::string> patronsOf(const std::string& resourceId) const {
        auto it = out_.find(resourceId);
        if (it == out_.end()) return {};
        return std::vector<std::string>(it->second.begin(), it->second.end());
    }

    // What the patron has right now (resource ids, sorted).
    std::vector<std::string> itemsOf(const std::string& patron) const {
        std::vector<std::string> ids;
        for (const auto& entry : out_)
            if (entry.second.count(patron) > 0) ids.push_back(entry.first);
        return ids;
    }

private:
    // `digital` says which kind of call this is (session or loan).
    void check(const std::string& patron, const Resource& r, bool digital) const {
        if (patron.empty()) throw std::invalid_argument("patron name must not be empty");
        if (r.isDigital() != digital)
            throw LendingError(r.id() + (r.isDigital()
                                             ? " is an electronic resource: open a session instead"
                                             : " is a print item: borrow it instead"));
    }

    void start(const std::string& patron, const std::string& id, bool digital) {
        const Resource& r = catalog_.get(id);  // NotFoundError
        check(patron, r, digital);
        if (hasOut(patron, id))
            throw LendingError(patron + (digital ? " already has a session on "
                                                 : " has already borrowed ") + id);
        catalog_.lend(id);  // NotAvailableError if every copy / seat is in use
        out_[id].insert(patron);
    }

    void finish(const std::string& patron, const std::string& id, bool digital) {
        const Resource& r = catalog_.get(id);  // NotFoundError
        check(patron, r, digital);
        if (!hasOut(patron, id))
            throw LendingError(patron + (digital ? " has no open session on "
                                                 : " has not borrowed ") + id);
        out_[id].erase(patron);
        catalog_.takeBack(id);
    }

    Catalog& catalog_;
    std::map<std::string, std::set<std::string>> out_;  // resource id -> patrons who have it
};

}  // namespace bookmgmt