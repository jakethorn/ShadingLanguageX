//
// Created by jaket on 02/07/2026.
//

#include "preprocess/preprocess.h"
#include "scan.h"
#include "error_handling/errors/CompileError.h"
#include "preprocess/parse_primitive.h"
#include "utils/container_utils.h"
#include "utils/token_utils.h"
#include "utils/Logger.h"

namespace mxslc::preprocess
{
    using container_utils::contains;
    using container_utils::position_of;
    using container_utils::extend;

    void preprocess(vector<Token>& tokens, const optional<fs::path>& src_path, CompileOptions& opts)
    {
        Preprocessor preprocessor{std::move(tokens), src_path, opts, false};
        preprocessor.preprocess();
        tokens = preprocessor.tokens();
    }

    Preprocessor::Preprocessor(vector<Token> tokens, const optional<fs::path>& src_path, CompileOptions& opts, const bool is_include)
        : Preprocessor{nullptr, std::move(tokens), src_path, opts, is_include}
    {

    }

    Preprocessor::Preprocessor(const Preprocessor* parent, vector<Token> tokens, const optional<fs::path>& src_path, CompileOptions& opts, const bool is_include)
        : TokenReader{std::move(tokens)}, parent_{parent}, path_{src_path}, opts_{opts}, is_include_{is_include}
    {

    }

    void Preprocessor::preprocess()
    {
        set_current_working_directory();
        define_file_macros();

        if (is_main())
        {
            for (const fs::path& path : opts_.includes())
                include_file(path);
        }

        while (not empty())
            process_next_token();
    }

    void Preprocessor::process_next_token()
    {
        if (consume(TokenType::Hash))
        {
            const Token token = consume();
            try
            {
                     if (token == "include")  process_include();
                else if (token == "library")  process_library();
                else if (token == "version")  process_version();
                else if (token == "define")   process_define();
                else if (token == "undef")    process_undef();
                else if (token == "if")       process_if();
                else if (token == "ifdef")    process_ifdef();
                else if (token == "ifndef")   process_ifndef();
                else if (token == "elif")     throw preprocess_error("Encountered #elif without an opening #if directive.");
                else if (token == "elifdef")  throw preprocess_error("Encountered #elifdef without an opening #if directive.");
                else if (token == "elifndef") throw preprocess_error("Encountered #elifndef without an opening #if directive.");
                else if (token == "else")     throw preprocess_error("Encountered #else without an opening #if directive.");
                else if (token == "endif")    throw preprocess_error("Encountered #endif without an opening #if directive.");
                else throw preprocess_error("Unknown preprocessor directive: #" + token.lexeme() + ".");
            }
            catch (ShadingLanguageXError& e)
            {
                // add debug info to error
                e.set_debug_info(token);
                throw;
            }
        }
        else
        {
            process_non_directive();
        }
    }

    void Preprocessor::process_include()
    {
        vector<Token> tokens = consume_and_expand_until(TokenType::Newline);
        const fs::path path = parse_primitive(std::move(tokens)).cast<fs::path>();
        include_file(path);
    }

    void Preprocessor::process_library()
    {
        vector<Token> tokens = consume_and_expand_until(TokenType::Newline);
        fs::path path = parse_primitive(std::move(tokens)).cast<fs::path>();
        opts_.add_library(std::move(path));
    }

    void Preprocessor::process_version()
    {
        const vector<Token> version_parts = consume_and_expand_until(TokenType::Newline);
        opts_.version = token_utils::join_tokens(version_parts);
    }

    void Preprocessor::process_define()
    {
        // TODO handle macro functions
        // TODO cont.: this is a macro function: #define FOO(x) x*2
        // TODO cont.: this is not a macro function: #define FOO (x) x*2
        // TODO cont.: the space matters, check for it using the tokens column index
        const string name = match_macro();
        vector<Token> body = consume_until(TokenType::Newline);
        define_macro(name, std::move(body));
    }

    void Preprocessor::process_undef()
    {
        undef_macro(match_macro());
    }

    void Preprocessor::process_if(const bool ignore)
    {
        vector<Token> tokens = consume_and_expand_until(TokenType::Newline);
        if (tokens.empty())
            throw preprocess_error(peek(), "Empty #if condition.");
        const bool condition = parse_primitive(std::move(tokens)).cast<bool>();
        process_remaining_if_blocks(condition, ignore);
    }

    void Preprocessor::process_ifdef(const bool ignore)
    {
        process_remaining_if_blocks(macro_is_defined(match_macro()), ignore);
    }

    void Preprocessor::process_ifndef(const bool ignore)
    {
        process_remaining_if_blocks(not macro_is_defined(match_macro()), ignore);
    }

    void Preprocessor::process_remaining_if_blocks(const bool condition, bool ignore)
    {
        if (condition and not ignore)
        {
            process_if_block();
            ignore = true;
        }
        else
        {
            consume_if_block();
        }

        const Token directive = match_directive();
        if (directive == "elif")
            process_if(ignore);
        else if (directive == "elifdef")
            process_ifdef(ignore);
        else if (directive == "elifndef")
            process_ifndef(ignore);
        else if (directive == "else")
            process_else_block(ignore);
    }

    void Preprocessor::process_else_block(const bool ignore)
    {
        if (not ignore)
            process_if_block();
        else
            consume_if_block();

        const Token directive = match_directive();
        if (directive != "endif")
            throw preprocess_error(directive, "Encountered more conditional directives after #else.");
    }

    void Preprocessor::process_if_block()
    {
        while (not end_of_if_block())
            process_next_token();
    }

    void Preprocessor::consume_if_block()
    {
        while (not end_of_if_block())
        {
            // nested if directive
            if (start_of_if_block())
            {
                const Token directive = match_directive();
                if (directive == "if")
                    process_if(/*ignore*/true);
                else if (directive == "ifdef")
                    process_ifdef(/*ignore*/true);
                else if (directive == "ifndef")
                    process_ifndef(/*ignore*/true);
            }
            else
            {
                consume();
            }
        }
    }

    bool Preprocessor::start_of_if_block() const
    {
        return peek() == TokenType::Hash and contains(vector{"if", "ifdef", "ifndef"}, peek(1));
    }

    bool Preprocessor::end_of_if_block() const
    {
        if (size() < 2)
            throw preprocess_error("Unterminated #if directive.");
        return peek() == TokenType::Hash and contains(vector{"elif", "elifdef", "elifndef", "else", "endif"}, peek(1));
    }

    void Preprocessor::process_non_directive()
    {
        Token token = consume();

        if (macro_is_defined(token.lexeme()))
        {
            vector<Token> tokens = expand_macro(token);
            add_tokens(std::move(tokens));
            return;
        }

        if (token == TokenType::Newline)
            define_macro(LINE, token.debug_info().line() + 1);
        else
            add_token(std::move(token));
    }

    void Preprocessor::include_file(const fs::path& path)
    {
        // resolve source
        const SourceRef source = opts_.resolve_source(path);

        // check for circular dependencies
        check_for_circular_dependency(source.path);
        if (already_included(source.path))
        {
            Logger::debug("Skipping already included file: " + source.path.string());
            return;
        }

        // scan source file
        vector<Token> tokens = scan_source(source);

        // preprocess tokens
        Preprocessor preprocessor{this, std::move(tokens), source.path, opts_, true};
        preprocessor.preprocess();
        add_tokens(preprocessor.tokens());

        // add included files to internal list
        included_files_.push_back(source.path);
        extend(included_files_, std::move(preprocessor.included_files_));

        // reset cwd and macros
        set_current_working_directory();
        define_file_macros();
    }

    void Preprocessor::define_macro(string name) const
    {
        opts_.add_macro({std::move(name)});
    }

    void Preprocessor::define_macro(string name, const string& body) const
    {
        opts_.add_macro({std::move(name), body});
    }

    void Preprocessor::define_macro(string name, vector<Token> body) const
    {
        opts_.add_macro({std::move(name), std::move(body)});
    }

    void Preprocessor::undef_macro(const string& name) const
    {
        opts_.remove_macro(name);
    }

    bool Preprocessor::macro_is_defined(const string& name) const
    {
        return opts_.has_macro(name);
    }

    vector<Token> Preprocessor::expand_macro(const Token& name) const
    {
        const string& lexeme = name.lexeme();

        if (opts_.has_macro(lexeme))
            return expand_macros(opts_.get_macro(lexeme).body());

        throw preprocess_error(name, "Macro not defined: " + lexeme + ".");
    }

    vector<Token> Preprocessor::expand_macros(const vector<Token>& tokens) const
    {
        vector<Token> result;
        result.reserve(tokens.size());
        for (const Token& token : tokens)
        {
            if (macro_is_defined(token.lexeme()))
                extend(result, expand_macro(token));
            else
                result.push_back(token);
        }

        return result;
    }

    Token Preprocessor::match_directive()
    {
        match(TokenType::Hash);
        Token directive = consume();
        if (contains(DIRECTIVES, directive))
            return directive;

        throw preprocess_error(directive, "Invalid directive: #" + directive.lexeme() + ".");
    }

    string Preprocessor::match_macro()
    {
        const Token token = consume();
        if (token == TokenType::Identifier and not contains(DIRECTIVES, token))
            return token.lexeme();
        throw preprocess_error(token, "Invalid macro name: " + token.lexeme() + ".");
    }

    vector<Token> Preprocessor::consume_and_expand_until(const TokenType token_type)
    {
        return expand_macros(consume_until(token_type));
    }

    void Preprocessor::set_current_working_directory() const
    {
        // An in-memory source need not have a directory of its own (its name
        // may just be the flat path from the directive), in which case there is
        // nothing useful to add to the search path.
        if (path_ and not path_->parent_path().empty())
            opts_.set_current_working_directory(path_->parent_path());
    }

    void Preprocessor::define_file_macros() const
    {
        define_macro(LINE, 1);

        if (path_)
            define_macro(FILE, "\"" + path_->filename().string() + "\"");
        else
            define_macro(FILE);

        undef_macro(MAIN);
        undef_macro(INCLUDE);

        if (is_main())
            define_macro(MAIN);
        else
            define_macro(INCLUDE);
    }

    void Preprocessor::add_token(Token&& tokens)
    {
        tokens_.emplace_back(std::move(tokens));
    }

    void Preprocessor::add_tokens(vector<Token>&& tokens)
    {
        tokens_.insert(tokens_.cend(), std::make_move_iterator(tokens.begin()), std::make_move_iterator(tokens.end()));
    }

    bool Preprocessor::already_included(const fs::path& path) const
    {
        if (contains(included_files_, path))
            return true;

        if (parent_)
            return parent_->already_included(path);

        return false;
    }

    void Preprocessor::check_for_circular_dependency(const fs::path& path) const
    {
        // The root of a compile started from a string has no file of its own,
        // so path_ may be unset. The message is built eagerly, so it must not
        // dereference path_ unconditionally.
        CompileError e = preprocess_error("Circular dependency detected" + (path_ ? " in " + path_->filename().string() : string{}) +
            " when including " + path.filename().string());

        if (path_ == path)
            throw e;

        try
        {
            if (parent_)
                parent_->check_for_circular_dependency(path);
        }
        catch (const CompileError&)
        {
            throw e;
        }
    }
}
