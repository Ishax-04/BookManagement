#pragma once
// Exception hierarchy. Catch LibraryError to handle any library-specific failure.

#include <stdexcept>
#include <string>

namespace bookmgmt {

class LibraryError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class NotFoundError : public LibraryError {
public:
    explicit NotFoundError(const std::string& id)
        : LibraryError("resource not found: " + id) {}
};

class DuplicateIdError : public LibraryError {
public:
    explicit DuplicateIdError(const std::string& id)
        : LibraryError("duplicate resource id: " + id) {}
};

// Thrown when a purchase would exceed a per-category quota (units or spend).
class QuotaExceededError : public LibraryError {
public:
    using LibraryError::LibraryError;
};

// Thrown when a purchase would exceed the overall budget.
class BudgetExceededError : public LibraryError {
public:
    using LibraryError::LibraryError;
};
// Thrown when cancelling an order number that does not exist.
class OrderNotFoundError : public LibraryError {
public:
    explicit OrderNotFoundError(int orderNo)
        : LibraryError("order not found: #" + std::to_string(orderNo)) {}
};

// Thrown when an order exists but cannot be cancelled: it was rejected, it is
// itself a cancellation record, or it has already been cancelled.
class OrderNotCancellableError : public LibraryError {
public:
    using LibraryError::LibraryError;
};
// Thrown when a purchase names a department that does not exist.
class UnknownDepartmentError : public LibraryError {
public:
    using LibraryError::LibraryError;
};
// Thrown when every copy of a print item is lent out, or every licensed seat
// of an electronic resource is in use.
class NotAvailableError : public LibraryError {
public:
    using LibraryError::LibraryError;
};

// Thrown for a lending request that makes no sense: wrong kind of resource,
// already borrowed, nothing to return, ...
class LendingError : public LibraryError {
public:
    using LibraryError::LibraryError;
};
// Thrown when amounts in different currencies are added, subtracted or compared.
class CurrencyMismatchError : public LibraryError {
public:
    using LibraryError::LibraryError;
};
}  // namespace bookmgmt
