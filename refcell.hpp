#ifndef REFCELL_HPP
#define REFCELL_HPP

#include <iostream>
#include <optional>
#include <stdexcept>
#include <memory>

class RefCellError : public std::runtime_error {
public:
    explicit RefCellError(const std::string& message) : std::runtime_error(message) {}
    virtual ~RefCellError() = default;
};

// Invalidly call an immutable borrow
class BorrowError : public RefCellError {
public:
    explicit BorrowError(const std::string& message) : RefCellError(message) {}
};

// Invalidly call a mutable borrow
class BorrowMutError : public RefCellError {
public:
    explicit BorrowMutError(const std::string& message) : RefCellError(message) {}
};

// Still has refs when destructed
class DestructionError : public RefCellError {
public:
    explicit DestructionError(const std::string& message) : RefCellError(message) {}
};

template <typename T>
class RefCell {
private:
    T value;

    // Shared state for borrow tracking
    struct BorrowState {
        int immutable_borrows = 0;
        bool mutable_borrow = false;
    };

    std::shared_ptr<BorrowState> borrow_state;
    std::shared_ptr<T> value_ptr;

public:
    // Forward declarations
    class Ref;
    class RefMut;

    // Constructor
    explicit RefCell(const T& initial_value)
        : value(initial_value)
        , borrow_state(std::make_shared<BorrowState>())
        , value_ptr(std::shared_ptr<T>(&value, [](T*){})) // Non-owning shared_ptr
    {
    }

    explicit RefCell(T&& initial_value)
        : value(std::move(initial_value))
        , borrow_state(std::make_shared<BorrowState>())
        , value_ptr(std::shared_ptr<T>(&value, [](T*){})) // Non-owning shared_ptr
    {
    }

    // Disable copying and moving for simplicity
    RefCell(const RefCell&) = delete;
    RefCell& operator=(const RefCell&) = delete;
    RefCell(RefCell&&) = delete;
    RefCell& operator=(RefCell&&) = delete;

    // Borrow methods
    Ref borrow() const {
        if (borrow_state->mutable_borrow) {
            throw BorrowError("Cannot borrow immutably when a mutable borrow exists");
        }
        return Ref(value_ptr, borrow_state);
    }

    std::optional<Ref> try_borrow() const {
        if (borrow_state->mutable_borrow) {
            return std::nullopt;
        }
        return Ref(value_ptr, borrow_state);
    }

    RefMut borrow_mut() {
        if (borrow_state->mutable_borrow || borrow_state->immutable_borrows > 0) {
            throw BorrowMutError("Cannot borrow mutably when any borrow exists");
        }
        return RefMut(value_ptr, borrow_state);
    }

    std::optional<RefMut> try_borrow_mut() {
        if (borrow_state->mutable_borrow || borrow_state->immutable_borrows > 0) {
            return std::nullopt;
        }
        return RefMut(value_ptr, borrow_state);
    }

    // Inner classes for borrows
    class Ref {
    private:
        std::shared_ptr<T> value_ptr;
        std::shared_ptr<BorrowState> borrow_state;
        bool is_valid;

    public:
        Ref(std::shared_ptr<T> vp, std::shared_ptr<BorrowState> bs)
            : value_ptr(vp), borrow_state(bs), is_valid(true) {
            borrow_state->immutable_borrows++;
        }

        ~Ref() {
            if (is_valid && borrow_state) {
                borrow_state->immutable_borrows--;
            }
        }

        const T& operator*() const {
            return *value_ptr;
        }

        const T* operator->() const {
            return value_ptr.get();
        }

        // Allow copying
        Ref(const Ref& other)
            : value_ptr(other.value_ptr)
            , borrow_state(other.borrow_state)
            , is_valid(other.is_valid) {
            if (is_valid) {
                borrow_state->immutable_borrows++;
            }
        }

        Ref& operator=(const Ref& other) {
            if (this != &other) {
                // Release current borrow
                if (is_valid && borrow_state) {
                    borrow_state->immutable_borrows--;
                }

                // Copy from other
                value_ptr = other.value_ptr;
                borrow_state = other.borrow_state;
                is_valid = other.is_valid;

                // Increment new borrow
                if (is_valid) {
                    borrow_state->immutable_borrows++;
                }
            }
            return *this;
        }

        // Allow moving
        Ref(Ref&& other) noexcept
            : value_ptr(std::move(other.value_ptr))
            , borrow_state(std::move(other.borrow_state))
            , is_valid(other.is_valid) {
            other.is_valid = false;
        }

        Ref& operator=(Ref&& other) noexcept {
            if (this != &other) {
                // Release current borrow
                if (is_valid && borrow_state) {
                    borrow_state->immutable_borrows--;
                }

                // Move from other
                value_ptr = std::move(other.value_ptr);
                borrow_state = std::move(other.borrow_state);
                is_valid = other.is_valid;
                other.is_valid = false;
            }
            return *this;
        }
    };

    class RefMut {
    private:
        std::shared_ptr<T> value_ptr;
        std::shared_ptr<BorrowState> borrow_state;
        bool is_valid;

    public:
        RefMut(std::shared_ptr<T> vp, std::shared_ptr<BorrowState> bs)
            : value_ptr(vp), borrow_state(bs), is_valid(true) {
            borrow_state->mutable_borrow = true;
        }

        ~RefMut() {
            if (is_valid && borrow_state) {
                borrow_state->mutable_borrow = false;
            }
        }

        T& operator*() {
            return *value_ptr;
        }

        T* operator->() {
            return value_ptr.get();
        }

        // Disable copying to ensure correct borrow rules
        RefMut(const RefMut&) = delete;
        RefMut& operator=(const RefMut&) = delete;

        // Allow moving
        RefMut(RefMut&& other) noexcept
            : value_ptr(std::move(other.value_ptr))
            , borrow_state(std::move(other.borrow_state))
            , is_valid(other.is_valid) {
            other.is_valid = false;
        }

        RefMut& operator=(RefMut&& other) noexcept {
            if (this != &other) {
                // Release current borrow
                if (is_valid && borrow_state) {
                    borrow_state->mutable_borrow = false;
                }

                // Move from other
                value_ptr = std::move(other.value_ptr);
                borrow_state = std::move(other.borrow_state);
                is_valid = other.is_valid;
                other.is_valid = false;
            }
            return *this;
        }
    };

    // Destructor
    ~RefCell() noexcept(false) {
        if (borrow_state->immutable_borrows > 0 || borrow_state->mutable_borrow) {
            throw DestructionError("RefCell destroyed while borrows still exist");
        }
    }
};

#endif // REFCELL_HPP
