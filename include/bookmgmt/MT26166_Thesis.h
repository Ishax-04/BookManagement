// MT26166 Ishwaani Batra

#pragma once

#include <string>

#include "bookmgmt/Resource.h"

namespace bookmgmt {

// A thesis or dissertation held by the library. Base class choice (Q3): Resource
// directly. A thesis is a print-style item with no seats or platform fee, so
// ElectronicResource does not fit, and it has no ISBN or edition, so Book does
// not fit either. Resource's default costFor() (unitPrice * copies) is correct,
// and the price defaults to zero because theses are usually free. The
// university is stored as the resource's publisher.
class Thesis : public Resource {
public:
    Thesis(std::string id, std::string title, std::string university,
           std::string degree, std::string supervisor, int year,
           Money unitPrice = Money{});

    const std::string& university() const { return publisher(); }
    const std::string& degree() const { return degree_; }
    const std::string& supervisor() const { return supervisor_; }

    ResourceCategory category() const override { return ResourceCategory::Thesis; }

protected:
    void printDetails(std::ostream& os) const override;

private:
    std::string degree_;
    std::string supervisor_;
};

}  // namespace bookmgmt
