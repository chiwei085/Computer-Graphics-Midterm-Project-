#include <exception>
#include <iostream>

#include "app.hpp"

int main(int argc, char** argv) {
    try {
        return rik_obj::run_app(argc, argv);
    }
    catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
