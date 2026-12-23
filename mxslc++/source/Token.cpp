//
// Created by jaket on 24/11/2025.
//

#include "Token.h"

#include "scan.h"
#include "runtime/Type.h"
#include "runtime/utils/monomorphize.h"
#include "error_handling/errors/CompileError.h"

namespace mxslc
{
    Token::Token(string lexeme) : lexeme_{std::move(lexeme)}
    {
        type_ = TokenType{lexeme_};
        if (type_ == TokenType::Unknown)
        {
            const vector<Token> tokens = scan_string(lexeme_);
            if (tokens.size() == 1)
                type_ = tokens[0].type();
        }
    }

    Token Token::monomorphize(const TypePtr& template_type) const
    {
        Token t{type(), runtime_utils::monomorphize(lexeme(), template_type)};
        t.set_debug_info(debug_info_);
        return t;
    }

    Primitive Token::literal() const
    {
        if (type_ == TokenType::Bool)
            return lexeme_ == "true";

        try
        {
            if (type_ == TokenType::Int)
                return std::stoi(lexeme_);
            if (type_ == TokenType::Float)
                return std::stof(lexeme_);
        }
        catch (std::out_of_range&)
        {
            const string type_name = type_ == TokenType::Int ? "Integer" : "Float";
            throw value_error(debug_info_, type_name + " value out of range: " + lexeme_ + ".");
        }
        catch (std::invalid_argument&)
        {
            const string type_name = type_ == TokenType::Int ? "integer" : "float";
            throw value_error(debug_info_, "Invalid " + type_name + " value: " + lexeme_ + ".");
        }

        if (type_ == TokenType::String)
        {
            if (lexeme_.size() < 2)
                throw value_error(debug_info_, "Invalid string literal: " + lexeme_ + ".");

            return lexeme_.substr(1, lexeme_.size() - 2);
        }

        if (type_ == TokenType::Filename)
        {
            if (lexeme_.size() < 3)
                throw value_error(debug_info_, "Invalid filename literal: " + lexeme_ + ".");

            return fs::path{lexeme_.substr(1, lexeme_.size() - 3)};
        }

        throw InternalError{"Not a literal: " + lexeme_ + "."};
    }
}
