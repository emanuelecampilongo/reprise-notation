// SPDX-License-Identifier: GPL-3.0-only
// Test-only subprocess: deterministic binary stdin to MusicXML stdout; never installed.
#include <iostream>
#include <iterator>
#include <string>

#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

int main()
{
#ifdef _WIN32
    if (_setmode(_fileno(stdin), _O_BINARY) < 0 || _setmode(_fileno(stdout), _O_BINARY) < 0) {
        return 2;
    }
#endif
    const std::string input(std::istreambuf_iterator<char>(std::cin), {});
    if (input != "raw fixture bytes; do not modify") {
        return 4;
    }
    std::cout << "<score-partwise version=\"4.0\"><part-list/></score-partwise>";
    return std::cout ? 0 : 5;
}
