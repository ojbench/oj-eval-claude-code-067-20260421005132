#include "refcell.hpp"
#include <iostream>

int main() {
    // Basic testing - to be replaced by the actual test code
    RefCell<int> cell(42);

    {
        auto ref1 = cell.borrow();
        auto ref2 = cell.borrow();
        std::cout << "Value: " << *ref1 << std::endl;
    }

    {
        auto ref_mut = cell.borrow_mut();
        *ref_mut = 100;
    }

    {
        auto ref = cell.borrow();
        std::cout << "New value: " << *ref << std::endl;
    }

    return 0;
}
