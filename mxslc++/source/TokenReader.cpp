//
// Created by jaket on 13/11/2025.
//

#include "TokenReader.h"

#include "common.h"
#include "error_handling/error_messages.h"
#include "utils/container_utils.h"

namespace mxslc
{
    using namespace container_utils;

    TokenReader::TokenReader(vector<Token> tokens) : tokens_{std::move(tokens)}
    {
        if (not tokens_.empty())
            debug_info_ = tokens_.front().debug_info();
    }

    size_t TokenReader::size() const
    {
        return tokens_.size() - index_;
    }

    bool TokenReader::empty() const
    {
        return index_ == tokens_.size();
    }

    void TokenReader::ignore(const TokenType token_type)
    {
        tokens_.erase(
            std::remove(tokens_.begin(), tokens_.end(), token_type),
            tokens_.end()
        );
    }

    const Token& TokenReader::peek(const size_t n) const
    {
        check_bounds(n);
        return tokens_[index_ + n];
    }

    Token TokenReader::consume()
    {
        check_bounds();
        return std::move(tokens_[index_++]);
    }

    optional<Token> TokenReader::consume(const vector<TokenType>& types)
    {
        if (empty())
            return std::nullopt;
        if (contains(types, peek().type()))
            return consume();
        return std::nullopt;
    }

    Token TokenReader::match_identifier_or_keyword()
    {
        Token token = consume();
        if (token == TokenType::Identifier or token.type().is_keyword())
            return token;
        throw syntax_error(token, "Unexpected token: " + token.lexeme() + ".");
    }

    void TokenReader::check_bounds(const size_t n) const
    {
        if (index_ + n >= tokens_.size())
            throw end_of_file_error(debug_info_);
        else
            debug_info_ = tokens_[index_ + n].debug_info();
    }
}
