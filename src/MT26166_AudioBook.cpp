// MT26166 Ishwaani Batra

#include "bookmgmt/MT26166_AudioBook.h"

#include <ostream>
#include <stdexcept>

namespace bookmgmt {

AudioBook::AudioBook(std::string id, std::string title, std::string narrator,
                     std::string publisher, int year, Money pricePerSeat,
                     std::string accessUrl, int durationMinutes, LicenseModel license,
                     Money platformFee)
    : ElectronicResource(std::move(id), std::move(title), std::move(publisher), year,
                         pricePerSeat, std::move(accessUrl), license, platformFee),
      narrator_(std::move(narrator)),
      durationMinutes_(durationMinutes) {
    if (durationMinutes_ < 1)
        throw std::invalid_argument("duration must be at least 1 minute");
}

void AudioBook::printDetails(std::ostream& os) const {
    ElectronicResource::printDetails(os);
    os << "  narrator: " << narrator_ << "\n"
       << "  duration: " << durationMinutes_ << " minutes\n";
}

}  // namespace bookmgmt
