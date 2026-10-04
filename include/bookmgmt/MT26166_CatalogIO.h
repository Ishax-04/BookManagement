// MT26166 Ishwaani Batra
#pragma once
// Saving a Catalog to a text file and loading it back.
//
// One resource per line, fields separated by '|':
//   TYPE|id|title|publisher|year|unitPrice(paise)|holdings|<fields of that type>
// TYPE is the category name (Book, ElectronicResource, Journal, EBook,
// AudioBook, Thesis); loading builds an object of the matching class.
// A backslash, '|' or line break inside a field is escaped with a backslash.
// Blank lines and lines starting with '#' are ignored.

#include <iosfwd>
#include <string>

#include "bookmgmt/Catalog.h"
#include "bookmgmt/Exceptions.h"

namespace bookmgmt {

// Thrown when a catalogue file cannot be read or is malformed.
class CatalogFormatError : public LibraryError {
public:
    using LibraryError::LibraryError;
};

// Writes every resource (and its holdings) to the stream / file.
// The file version throws std::runtime_error if the file cannot be written.
void saveCatalog(const Catalog& catalog, std::ostream& os);
void saveCatalog(const Catalog& catalog, const std::string& path);

// Builds a new Catalog from the stream / file. Throws CatalogFormatError (with
// the line number) if anything is wrong; nothing is returned in that case.
Catalog loadCatalog(std::istream& is);
Catalog loadCatalog(const std::string& path);

}  // namespace bookmgmt