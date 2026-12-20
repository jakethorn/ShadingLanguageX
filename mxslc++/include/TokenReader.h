//
// Created by jaket on 13/11/2025.
//

#ifndef FENNEC_TOKENREADER_H
#define FENNEC_TOKENREADER_H

#include "common.h"
#include "Token.h"
#include "TokenType.h"
#include "error_handling/errors/CompileError.h"

namespace mxslc
{
    class TokenReader
    {
    public:
        TokenReader() = default;
        explicit TokenReader(vector<Token> tokens);

        size_t size() const;
        bool empty() const;

        void ignore(TokenType token_type);

        const Token& peek(size_t n = 0) const;

        Token consume();
        optional<Token> consume(const vector<TokenType>& types);

        template<typename... Args>
        optional<Token> consume(const Args&... types)
        {
            if (empty())
                return std::nullopt;

            const Token& token = peek();
            if ((... || (token == types)))
            {
                return consume();
            }

            return std::nullopt;
        }

        template<typename... Args>
        vector<Token> consume_while(const Args&... types)
        {
            vector<Token> tokens;
            while (optional<Token> token = consume(types...))
            {
                tokens.push_back(std::move(*token));
            }

            return tokens;
        }

        template<typename... Args>
        vector<Token> consume_until(const Args&... types)
        {
            vector<Token> tokens;
            while (not (... || (peek() == types)))
            {
                tokens.push_back(consume());
            }

            return tokens;
        }

        template<typename... Args>
        Token match(const Args&... types)
        {
            const Token& token = peek();
            if ((... || (token == types)))
            {
                return consume();
            }

            throw syntax_error(token, "Unexpected token: " + token.lexeme() + ".");
        }

        Token match_identifier_or_keyword();

    private:
        void check_bounds(size_t n = 0) const;

        vector<Token> tokens_;
        size_t index_{0};

        mutable DebugInfo debug_info_;
    };
}

#endif //FENNEC_TOKENREADER_H
