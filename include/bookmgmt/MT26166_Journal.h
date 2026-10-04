// MT26166 Ishwaani Batra
#pragma once

#include <string>

#include "bookmgmt/Resource.h"

namespace bookmgmt {

// A print journal bought as a subscription.
// unitPrice = annual price for one copy.
// costFor(copies) = unitPrice * copies * subscriptionYears.
class Journal : public Resource {
public:
    Journal(std::string id, std::string title, std::string issn,
            std::string publisher, int year, Money annualPrice,
            int issuesPerYear, int subscriptionYears = 1);

    const std::string& issn() const { return issn_; }
    int issuesPerYear() const { return issuesPerYear_; }
    int subscriptionYears() const { return subscriptionYears_; }
    std::string standardNumber() const override { return issn_; }

    ResourceCategory category() const override { return ResourceCategory::Journal; }
    Money costFor(int copies) const override;

protected:
    void printDetails(std::ostream& os) const override;

private:
    std::string issn_;
    int issuesPerYear_;
    int subscriptionYears_;
};

}  // namespace bookmgmt