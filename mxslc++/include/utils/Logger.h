//
// Created by jaket on 27/07/2026.
//

#ifndef MXSLC_LOGGER_H
#define MXSLC_LOGGER_H

#include "common.h"

namespace mxslc
{
    class ShadingLanguageXError;

    class Logger
    {
    public:
        enum Level
        {
            Debug,
            Info,
            Warning,
            Error
        };

        static void debug(const string& message);
        static void info(const string& message);
        static void warning(const string& message);
        static void error(const string& message);
        static void error(const ShadingLanguageXError& e);

        static void disable();
        static void disable(Level level);

        static void enable();
        static void enable(Level level);

    private:
        static void print(Level level, const string& message);

        inline static unordered_set<Level> disabled_levels_;
    };
}

#endif //MXSLC_LOGGER_H
