// MT26166 Ishwaani Batra
#pragma once
// DepartmentBudgets: one Budget (with its own quotas) for each department.

#include <map>
#include <ostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "bookmgmt/Budget.h"
#include "bookmgmt/Exceptions.h"
#include "bookmgmt/Money.h"

namespace bookmgmt {

class DepartmentBudgets {
public:
    // Creates a department with its own total budget; returns it so quotas can
    // be set straight away. Throws std::invalid_argument for an empty or
    // duplicate name.
    Budget& add(const std::string& name, Money total) {
        if (name.empty()) throw std::invalid_argument("department name must not be empty");
        auto result = budgets_.emplace(name, Budget(total));
        if (!result.second) throw std::invalid_argument("duplicate department: " + name);
        return result.first->second;
    }

    bool has(const std::string& name) const { return budgets_.count(name) > 0; }

    // Throws UnknownDepartmentError if there is no such department.
    Budget& get(const std::string& name) {
        auto it = budgets_.find(name);
        if (it == budgets_.end()) throw UnknownDepartmentError("unknown department: " + name);
        return it->second;
    }
    const Budget& get(const std::string& name) const {
        auto it = budgets_.find(name);
        if (it == budgets_.end()) throw UnknownDepartmentError("unknown department: " + name);
        return it->second;
    }

    std::vector<std::string> names() const {
        std::vector<std::string> out;
        for (const auto& entry : budgets_) out.push_back(entry.first);
        return out;
    }

    void print(std::ostream& os) const {
        for (const auto& entry : budgets_) {
            os << "Department " << entry.first << ":\n";
            entry.second.print(os);
        }
    }

private:
    std::map<std::string, Budget> budgets_;
};

}  // namespace bookmgmt