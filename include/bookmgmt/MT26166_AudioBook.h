// MT26166 Ishwaani Batra

#pragma once

#include <string>

#include "bookmgmt/ElectronicResource.h"

namespace bookmgmt {

// An audiobook. Base class choice (Q3): ElectronicResource, because an audiobook
// is accessed online and licensed per concurrent listener (a "seat"), so it needs
// the access URL, licence model, platform fee and the seat-based costFor() that
// ElectronicResource already provides. Only the narrator and duration are new.
class AudioBook : public ElectronicResource {
public:
    AudioBook(std::string id, std::string title, std::string narrator,
              std::string publisher, int year, Money pricePerSeat,
              std::string accessUrl, int durationMinutes,
              LicenseModel license = LicenseModel::AnnualSubscription,
              Money platformFee = Money{});

    const std::string& narrator() const { return narrator_; }
    int durationMinutes() const { return durationMinutes_; }

    ResourceCategory category() const override { return ResourceCategory::AudioBook; }

protected:
    void printDetails(std::ostream& os) const override;

private:
    std::string narrator_;
    int durationMinutes_;
};

}  // namespace bookmgmt
