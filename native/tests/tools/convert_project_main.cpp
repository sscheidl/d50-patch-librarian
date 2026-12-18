// Test-only tool for tests/tools/read_native_project.py: opens a project and saves it natively.
#include "storage/project_document.hpp"

#include <QFile>

#include <iostream>

int main(const int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "usage: d50_convert_project <source> <target>\n";
        return 2;
    }
    d50::storage::ProjectDocument document;
    if (const auto opened = document.open(QFile::decodeName(argv[1])); !opened) {
        std::cerr << opened.error().describe() << '\n';
        return 1;
    }
    if (const auto saved = document.save_as(QFile::decodeName(argv[2]), d50::storage::Overwrite::forbidden); !saved) {
        std::cerr << saved.error().describe() << '\n';
        return 1;
    }
    return 0;
}
