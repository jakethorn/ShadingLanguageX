//
// Created by jaket on 02/12/2026.
//

#ifndef MXSLC_ERRORREPORTER_H
#define MXSLC_ERRORREPORTER_H

#include "common.h"
#include "ErrorContext.h"

namespace mxslc
{
    class ShadingLanguageXError;
    class DebugInfo;

    class ErrorReporter
    {
    public:
        static void report(string message);
        static void report(const ShadingLanguageXError& error);
        static void report(DebugInfo debug_info, string message);
        static void report(DebugInfo debug_info, const ShadingLanguageXError& error);
        static void report(string category, DebugInfo debug_info, string message);

        static size_t size();
        static bool empty();

        static void throw_if_errors();
        static void clear();

        static void add_file(fs::path file);
        static void add_file(fs::path file, string contents);
        static ErrorContext get_error_context(const DebugInfo& debug_info, size_t context_size = 1);

    private:
        static vector<ShadingLanguageXError> errors_;
        static unordered_map<fs::path, string> files_;
    };
}

#endif //MXSLC_ERRORREPORTER_H
