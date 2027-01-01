//
// Created by jaket on 03/07/2026.
//

#include "preprocess/Macro.h"

#include "scan.h"
#include "common.h"
#include "error_handling/errors/CompileError.h"
#include "preprocess/preprocess.h"
#include "utils/container_utils.h"

namespace mxslc::preprocess
{
    using container_utils::contains;
    using container_utils::index_of;
    using container_utils::extend;

    Macro::Macro(string name) : Macro{std::move(name), vector<Token>{}} { }
    Macro::Macro(string name, const string& body) : Macro{std::move(name), scan_string(body)} { }
    Macro::Macro(string name, vector<Token> body) : name_{std::move(name)}, body_{std::move(body)}
    {
        validate();
    }

    vector<Token> Macro::body(const vector<vector<Token>>& args) const
    {
        if (args.size() != params_.size())
            throw preprocess_error("Macro '" + name_ + "' expected " + std::to_string(params_.size()) + " arguments, but received " + std::to_string(args.size()) + ".");

        vector<Token> result;
        for (const Token& token : body_)
        {
            if (const size_t i = index_of(params_, token); i != params_.size())
            {
                extend(result, args[i]);
            }
            else
            {
                result.push_back(token);
            }
        }

        return result;
    }

    void Macro::validate() const
    {
        if (Token{name_} != TokenType::Identifier or contains(Preprocessor::DIRECTIVES, name_))
            throw preprocess_error("Invalid macro name: " + name_ + ".");
    }
}
