#include <boost/ut.hpp>
#include <cstdlib>
#include <vector>

int main(int argc, char** argv)
{
    std::vector<char const*> arguments(argv, argv + argc);

    return boost::ut::cfg<>.run({
        .report_errors = true,
        .argc = static_cast<int>(arguments.size()),
        .argv = arguments.data()
    }) ? EXIT_FAILURE : EXIT_SUCCESS;
}
