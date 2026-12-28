#include <iostream>

#include "common.h"
#include "utils/parse_cli_args.h"
#include "compile.h"
#include "decompile/decompile.h"
#include "utils/Logger.h"

using namespace mxslc;

int main(const int argc, char* argv[])
{
    try
    {
        if (const CommandLineArgs args = parse_cli_args(argc, argv); args.is_valid)
        {
            if (args.action == Action::Compile)
            {
                const fs::path output_file = compile_to_file(args.input_file, args.options);
                std::cout << "Material successfully compiled to " << output_file.string() << "\n";
            }

            if (args.action == Action::Decompile)
            {
                const fs::path output_file = decompile_to_file(args.input_file, args.options.output_file);
                std::cout << "Material successfully decompiled to " << output_file.string() << "\n";
            }
        }
    }
    catch (const ShadingLanguageXError& e)
    {
        Logger::error(e);
        return 1;
    }
    catch (const std::exception& e)
    {
        Logger::error(e.what());
        return 1;
    }

    return 0;
}
