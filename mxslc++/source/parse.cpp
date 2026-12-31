//
// Created by jaket on 13/11/2025.
//

#include "parse.h"

#include "expressions/CompoundAssignment.h"
#include "expressions/DotOperator.h"
#include "expressions/UnnamedConstructor.h"
#include "expressions/ExpressionFactory.h"
#include "expressions/FunctionCall.h"
#include "expressions/Identifier.h"
#include "expressions/IfExpression.h"
#include "expressions/IncrementOperator.h"
#include "expressions/IndexingOperator.h"
#include "expressions/interface.h"
#include "expressions/Literal.h"
#include "expressions/MethodCall.h"
#include "expressions/NamedConstructor.h"
#include "expressions/RangeExpression.h"
#include "expressions/SwitchExpression.h"
#include "expressions/ThisExpression.h"
#include "expressions/TypeOfOperator.h"
#include "expressions/VariableDefinitionExpression.h"
#include "expressions/NullExpression.h"
#include "expressions/DefaultExpression.h"
#include "expressions/DefaultGeomPropExpression.h"
#include "expressions/NodeExpression.h"
#include "runtime/interface.h"
#include "runtime/Parameter.h"
#include "runtime/Argument.h"
#include "runtime/ParameterList.h"
#include "runtime/Field.h"
#include "runtime/Attribute.h"
#include "runtime/Type.h"
#include "statements/BlockStatement.h"
#include "statements/ClassDefinition.h"
#include "statements/ConstructorDefinition.h"
#include "statements/DocumentAttribute.h"
#include "statements/ExpressionStatement.h"
#include "statements/ForEachLoop.h"
#include "statements/FunctionDefinition.h"
#include "statements/IfStatement.h"
#include "statements/interface.h"
#include "statements/MultiVariableDefinition.h"
#include "statements/PrintStatement.h"
#include "statements/ReturnStatement.h"
#include "statements/VariableDefinition.h"
#include "statements/UsingDeclaration.h"
#include "statements/VariableAssignment.h"
#include "error_handling/ErrorReporter.h"
#include "error_handling/errors/InternalError.h"
#include "error_handling/errors/CompileError.h"

namespace mxslc
{
    using container_utils::contains;

    namespace
    {
        ExprPtr as_tuple(vector<ExprPtr> exprs)
        {
            return create_expression<UnnamedConstructor>(std::move(exprs));
        }
    }

    vector<StmtPtr> parse(vector<Token> tokens)
    {
        return Parser{std::move(tokens)}.parse();
    }

    Parser::Parser(vector<Token> tokens) : TokenReader{std::move(tokens)}
    {
        ignore(TokenType::Newline);
    }

    vector<StmtPtr> Parser::parse()
    {
        vector<StmtPtr> stmts;

        try
        {
            while (not empty())
            {
                // null statements means an error occurred
                // the error would have been reported to ErrorReporter, so we can just ignore it and continue
                if (StmtPtr stmt = statement())
                    stmts.push_back(std::move(stmt));
            }
        }
        // some syntax errors are so bad they create internal errors (most commonly unexpected eof errors)
        // guard against them here, reporting them only if there are no syntax errors
        catch (const InternalError&)
        {
            if (ErrorReporter::empty())
                throw;
        }

        ErrorReporter::throw_if_errors();

        return stmts;
    }

    StmtPtr Parser::statement()
    {
        DebugInfo debug_info;
        StmtPtr stmt;

        try
        {
            // grab debug info
            debug_info = peek().debug_info();

            // place breakpoint here to debug parser
            if (consume(TokenType::Break))
                match(';');

            // parse statement
            AttributeList attrs = attributes();
            stmt = bare_statement();
            stmt->set_attributes(std::move(attrs));

            // accept multiple semicolons after statement
            consume_while(';');
        }
        catch (const CompileError& e)
        {
            // report compile error
            ErrorReporter::report(debug_info, e);

            // fast-forward to next statement
            consume_until(';');
            consume();
        }
        catch (InternalError& e)
        {
            // set debug info and re-throw
            e.set_debug_info(debug_info);
            throw;
        }

        return stmt;
    }

    StmtPtr Parser::bare_statement()
    {
        if (peek() == "@@")
        {
            return document_attribute();
        }

        if (peek() == TokenType::Print)
        {
            return print_statement();
        }

        if (peek() == TokenType::Class)
        {
            return class_definition();
        }

        if (peek() == TokenType::Using)
        {
            return using_declaration();
        }

        if (peek() == TokenType::For)
        {
            return for_loop();
        }

        if (peek() == TokenType::If)
        {
            return if_statement();
        }

        if (peek() == TokenType::Return)
        {
            return return_statement();
        }

        ModifierList mods = modifiers();

        if (is_typed_definition())
        {
            TypePtr type_ = type();

            if (peek(1) == '=' or peek(1) == ';')
            {
                return variable_definition(std::move(mods), std::move(type_));
            }
            if (peek(1) == ',')
            {
                return multi_variable_definition(std::move(mods), std::move(type_));
            }
            if (peek(1) == '<' or peek(1) == '(' or peek(1) == TokenType::FatArrow)
            {
                return function_definition(std::move(mods), std::move(type_));
            }
        }

        mods.validate(TokenType::Comptime);

        if (peek() == '{')
        {
            return block_statement(std::move(mods), /*scoped*/true);
        }

        ExprPtr expr = expression(mods);

        if (peek() == '=' or peek() == ',')
        {
            return variable_assignment(std::move(expr));
        }

        if (peek() == ';')
        {
            return expression_statement(std::move(expr));
        }

        throw syntax_error(peek(), "Unexpected token: " + peek().lexeme() + ".");
    }

    StmtPtr Parser::print_statement()
    {
        Token token = match(TokenType::Print);

        vector<ExprPtr> exprs;
        do
        {
            exprs.push_back(expression());
        }
        while (consume(',') and peek() != ';');
        match(';');

        return create_statement<PrintStatement>(std::move(exprs), std::move(token));
    }

    StmtPtr Parser::variable_definition(ModifierList mods, TypePtr type)
    {
        Token name = match(TokenType::Identifier);
        ExprPtr expr = consume('=') ? expression() : nullptr;
        match(';');

        return create_statement<VariableDefinition>(
            std::move(mods),
            std::move(type),
            string{name.lexeme()},
            std::move(expr),
            std::move(name)
        );
    }

    StmtPtr Parser::multi_variable_definition(ModifierList mods, TypePtr type_)
    {
        vector<Field> fields;
        Token name = match(TokenType::Identifier);
        Token token{name};
        fields.emplace_back(std::move(mods), std::move(type_), name.lexeme(), Field::Usage::MultiVarDef);
        while (consume(','))
        {
            if (peek() == TokenType::Identifier and (peek(1) == ',' or peek(1) == '=' or peek(1) == ';'))
            {
                name = match(TokenType::Identifier);
                fields.emplace_back(fields.back().modifiers(), fields.back().type(), name.lexeme(), Field::Usage::MultiVarDef);
            }
            else
            {
                mods = modifiers();
                type_ = type();
                name = match(TokenType::Identifier);
                fields.emplace_back(std::move(mods), std::move(type_), name.lexeme(), Field::Usage::MultiVarDef);
            }
        }

        ExprPtr rhs = nullptr;
        if (consume('='))
        {
            rhs = expression();

            if (peek() == ',')
            {
                vector rhs_exprs{rhs};
                while (consume(','))
                    rhs_exprs.push_back(expression());
                rhs = as_tuple(std::move(rhs_exprs));
            }
        }

        match(';');

        return create_statement<MultiVariableDefinition>(
            create_type(std::move(fields)),
            std::move(rhs),
            std::move(token)
        );
    }

    StmtPtr Parser::variable_assignment(ExprPtr lhs)
    {
        vector lhs_exprs{lhs};

        // handle multi-var assignment (e.g., a, b = 1, 2)
        while (consume(','))
            lhs_exprs.push_back(expression());

        Token token = match('=');

        // parse rhs
        ExprPtr rhs;
        if (peek() == TokenType::If)
        {
            // special handling for if-expressions
            rhs = if_expression(lhs_exprs.size() == 1 ? lhs : as_tuple(lhs_exprs));
        }
        else
        {
            rhs = expression();

            if (peek() == ',')
            {
                // combine comma separated expressions into a tuple
                vector rhs_exprs{rhs};
                while (consume(','))
                    rhs_exprs.push_back(expression());

                rhs = as_tuple(std::move(rhs_exprs));
            }
        }

        match(';');

        return create_statement<VariableAssignment>(std::move(lhs_exprs), std::move(rhs), std::move(token));
    }

    StmtPtr Parser::function_definition(ModifierList mods, TypePtr type)
    {
        Token name;
        vector<TypePtr> template_types;
        optional<ParameterList> params;

        try
        {
            // parse function header
            name = match(TokenType::Identifier);
            template_types = template_list();

            params = optional_list<Parameter, ParameterList>('(', ')', [this](const size_t i){ return parameter(i); });
            if (not params)
                match(TokenType::FatArrow);
        }
        catch (const CompileError& e)
        {
            // report compile error
            ErrorReporter::report(name, e);

            // fast-forward to body
            do
            {
                consume_until(')', TokenType::FatArrow);
                consume();
            } while (peek() != '{');
        }

        // parse function body
        StmtPtr body = block_statement();

        return create_statement<FunctionDefinition>(
            std::move(mods),
            std::move(type),
            string{name.lexeme()},
            std::move(template_types),
            std::move(params),
            std::move(body),
            std::move(name)
        );
    }

    StmtPtr Parser::class_definition()
    {
        Token token;
        string name;
        vector<TypePtr> template_types;
        TypePtr parent;

        try
        {
            // parse class header
            token = match(TokenType::Class);
            name = match(TokenType::Identifier).lexeme();
            template_types = template_list();
            parent = consume(':') ? type() : nullptr;
        }
        catch (const CompileError& e)
        {
            // report compile error
            ErrorReporter::report(token, e);

            // fast-forward to body
            consume_until('{');
            consume();
        }

        match('{');
        vector<StmtPtr> body;
        while (not consume('}'))
        {
            if (is_constructor_definition())
                body.push_back(constructor_definition());
            else
                body.push_back(statement());
        }
        consume(';');

        return create_statement<ClassDefinition>(std::move(name), std::move(template_types), std::move(parent), std::move(body), std::move(token));
    }

    StmtPtr Parser::constructor_definition()
    {
        ModifierList mods;
        Token class_name;
        ParameterList params;

        try
        {
            // parse constructor header
            mods = modifiers();
            class_name = match(TokenType::Identifier);
            params = list<Parameter>('(', ')', [this](const size_t i){ return parameter(i); });
        }
        catch (const CompileError& e)
        {
            // report compile error
            ErrorReporter::report(class_name, e);

            // fast-forward to body
            do
            {
                consume_until(')');
                consume();
            } while (peek() != '{');
        }

        StmtPtr body = block_statement();

        return create_statement<ConstructorDefinition>(
            std::move(mods),
            string{class_name.lexeme()},
            std::move(params),
            std::move(body),
            std::move(class_name)
        );
    }

    StmtPtr Parser::using_declaration()
    {
        Token token = match(TokenType::Using);
        string name = match(TokenType::Identifier).lexeme();
        match('=');
        TypePtr type_ = type();
        match(';');

        return create_statement<UsingDeclaration>(std::move(name), std::move(type_), std::move(token));
    }

    StmtPtr Parser::for_loop()
    {
        Token token;
        ModifierList mods;
        TypePtr type_;
        string name;
        ExprPtr range_expr;

        try
        {
            // parse for loop header
            token = match(TokenType::For);
            match('(');
            mods = modifiers();
            type_ = type();
            name = match(TokenType::Identifier).lexeme();
            match(TokenType::From);
            range_expr = expression();
            match(')');
        }
        catch (const CompileError& e)
        {
            // report compile error
            ErrorReporter::report(token, e);

            // fast-forward to body
            do
            {
                consume_until(')');
                consume();
            } while (peek() != '{');
        }

        StmtPtr body = block_statement();

        return create_statement<ForEachLoop>(std::move(token), std::move(mods), std::move(type_), std::move(name), std::move(range_expr), std::move(body));
    }

    StmtPtr Parser::expression_statement(ExprPtr expr)
    {
        match(';');
        return create_statement<ExpressionStatement>(std::move(expr));
    }

    StmtPtr Parser::block_statement(ModifierList mods, const bool scoped)
    {
        Token token = match('{');
        vector<StmtPtr> body;
        while (not consume('}'))
        {
            if (StmtPtr stmt = statement())
                body.push_back(std::move(stmt));
        }
        return create_statement<BlockStatement>(std::move(mods), std::move(body), scoped, std::move(token));
    }

    StmtPtr Parser::if_statement()
    {
        Token token;
        ExprPtr cond_expr;

        try
        {
            token = match(TokenType::If);
            match('(');
            cond_expr = expression();
            match(')');
        }
        catch (const CompileError& e)
        {
            // report compile error
            ErrorReporter::report(token, e);

            // fast-forward to body
            do
            {
                consume_until(')');
                consume();
            } while (peek() != '{');
        }

        StmtPtr then_block = block_statement();

        StmtPtr else_block = nullptr;
        if (consume(TokenType::Else))
        {
            if (peek() == TokenType::If)
            {
                else_block = if_statement();
            }
            else
            {
                else_block = block_statement();
            }
        }

        return create_statement<IfStatement>(std::move(token), std::move(cond_expr), std::move(then_block), std::move(else_block));
    }

    StmtPtr Parser::document_attribute()
    {
        Token token = match("@@");
        Attribute attr = attribute();
        return create_statement<DocumentAttribute>(std::move(token), std::move(attr));
    }

    Attribute Parser::attribute()
    {
        string child;
        if (peek(1) == '.')
        {
            child = match_identifier_or_keyword().lexeme();
            match('.');
        }

        const vector<Token> name_tokens = consume_until(TokenType::String);
        string name = Stringable::join(name_tokens);

        string value = match(TokenType::String).literal<string>();

        return Attribute{std::move(child), std::move(name), std::move(value)};
    }

    AttributeList Parser::attributes()
    {
        vector<Attribute> result;
        while (consume('@'))
            result.push_back(attribute());
        return AttributeList{result};
    }

    ModifierList Parser::modifiers()
    {
        auto modifiers_ = [this]() -> ModifierList {
            const bool expect_closer = consume("[[") != std::nullopt;

            const vector<Token> mod_tokens = consume_while(
                TokenType::Const,
                TokenType::Mutable,
                TokenType::Global,
                TokenType::Geomprop,
                TokenType::Nodegraph,
                TokenType::Nodedef,
                TokenType::Inline,
                TokenType::Default,
                TokenType::Comptime,
                TokenType::Ref,
                TokenType::Out,
                TokenType::Uniform
            );

            if (expect_closer)
                match("]]");

            return ModifierList{mod_tokens};
        };

        ModifierList mods;
        while (true)
        {
            ModifierList next_mods = modifiers_();
            if (next_mods.empty())
                break;
            mods.extend(next_mods);
        }

        return mods;
    }

    // the same as modifiers(), but without default, comptime, geomprop
    ModifierList Parser::argument_modifiers()
    {
        auto modifiers_ = [this]() -> ModifierList {
            const bool expect_closer = consume("[[") != std::nullopt;

            const vector<Token> mod_tokens = consume_while(
                TokenType::Const,
                TokenType::Mutable,
                TokenType::Global,
                TokenType::Nodegraph,
                TokenType::Nodedef,
                TokenType::Inline,
                TokenType::Ref,
                TokenType::Out,
                TokenType::Uniform
            );

            if (expect_closer)
                match("]]");

            return ModifierList{mod_tokens};
        };

        ModifierList mods;
        while (true)
        {
            ModifierList next_mods = modifiers_();
            if (next_mods.empty())
                break;
            mods.extend(next_mods);
        }

        return mods;
    }

    TypePtr Parser::type()
    {
        TypePtr type_;
        if (const optional<Token> name = consume(TokenType::Identifier))
        {
            type_ = create_type(name->lexeme());
        }
        else
        {
            vector<Field> fields = list<Field>('{', '}', [this](const size_t){ return field(); });
            type_ = create_type(std::move(fields));
        }

        if (consume('['))
        {
            if (consume(']'))
            {
                type_ = Type::tuple_of(type_);
            }
            else
            {
                int n = match(TokenType::Int).literal<int>();
                type_= create_type(type_, n);
                match(']');
            }
        }

        return type_;
    }

    Field Parser::field()
    {
        ModifierList mods = modifiers();
        TypePtr type_ = type();
        const optional<Token> name = consume(TokenType::Identifier);
        return Field{std::move(mods), std::move(type_), name ? name->lexeme() : ""};
    }

    Parameter Parser::parameter(const size_t index)
    {
        AttributeList attrs = attributes();
        ModifierList mods = modifiers();
        TypePtr type_ = type();
        const Token name = match(TokenType::Identifier);
        ExprPtr expr = consume('=') ? expression() : nullptr;
        return Parameter{std::move(attrs), std::move(mods), std::move(type_), name.lexeme(), std::move(expr), index, name};
    }

    vector<TypePtr> Parser::template_list()
    {
        if (peek() == '<')
            return list<TypePtr>('<', '>', [this](const size_t){ return type(); });
        return {};
    }

    StmtPtr Parser::return_statement()
    {
        Token token = match(TokenType::Return);

        ExprPtr return_expr = nullptr;
        if (not consume(';'))
        {
            return_expr = expression();
            match(';');
        }

        return create_statement<ReturnStatement>(std::move(return_expr), std::move(token));
    }

    ExprPtr Parser::expression(const ModifierList& mods)
    {
        const bool is_comptime = mods.contains(TokenType::Comptime) or consume(TokenType::Comptime).has_value();

        ExprPtr expr = logical();
        if (is_comptime)
            expr->set_modifiers(TokenType::Comptime);
        return expr;
    }

    ExprPtr Parser::logical()
    {
        ExprPtr expr = equality();

        const vector<TokenType> ops = in_abs_ ?
            vector<TokenType>{'&', TokenType::And, TokenType::Or, TokenType::Xor} :
            vector<TokenType>{'&', '|', TokenType::And, TokenType::Or, TokenType::Xor};

        while (optional<Token> op = consume(ops))
        {
            ExprPtr right = equality();
            expr = ExpressionFactory::binary(std::move(expr), std::move(*op), std::move(right));
        }

        return expr;
    }

    ExprPtr Parser::equality()
    {
        ExprPtr expr = relational();

        while (optional<Token> op = consume("=="s, "!="s))
        {
            ExprPtr right = relational();
            expr = ExpressionFactory::binary(std::move(expr), std::move(*op), std::move(right));
        }

        return expr;
    }

    ExprPtr Parser::relational()
    {
        ExprPtr left = range();
        ExprPtr middle;
        ExprPtr right;

        optional<Token> op1 = consume('>', ">="s, '<', "<="s);
        if (op1)
            middle = range();

        optional<Token> op2 = consume('>', ">="s, '<', "<="s);
        if (op2)
            right = range();

        if (right)
            return ExpressionFactory::ternary_relational(std::move(left), std::move(*op1), std::move(middle), std::move(*op2), std::move(right));
        if (middle)
            return ExpressionFactory::binary(std::move(left), std::move(*op1), std::move(middle));
        return left;
    }

    ExprPtr Parser::range()
    {
        ExprPtr expr1 = term();

        if (optional<Token> to = consume(TokenType::To))
        {
            ExprPtr expr2 = term();
            return create_expression<RangeExpression>(std::move(expr1), std::move(expr2), std::move(*to));
        }

        if (optional<Token> colon = consume(':'))
        {
            ExprPtr expr2 = term();
            if (consume(':'))
            {
                ExprPtr expr3 = term();
                return create_expression<RangeExpression>(std::move(expr1), std::move(expr2), std::move(expr3), std::move(*colon));
            }
            else
            {
                return create_expression<RangeExpression>(std::move(expr1), std::move(expr2), std::move(*colon));
            }
        }

        return expr1;
    }

    ExprPtr Parser::term()
    {
        ExprPtr expr = factor();

        while (optional<Token> op = consume('+', '-'))
        {
            ExprPtr right = factor();
            expr = ExpressionFactory::binary(std::move(expr), std::move(*op), std::move(right));
        }

        return expr;
    }

    ExprPtr Parser::factor()
    {
        ExprPtr expr = exponent();

        while (optional<Token> op = consume('*', '/', '%'))
        {
            ExprPtr right = exponent();
            expr = ExpressionFactory::binary(std::move(expr), std::move(*op), std::move(right));
        }

        return expr;
    }

    ExprPtr Parser::exponent()
    {
        ExprPtr expr = unary();

        while (optional<Token> op = consume('^'))
        {
            ExprPtr right = unary();
            expr = ExpressionFactory::binary(std::move(expr), std::move(*op), std::move(right));
        }

        return expr;
    }

    ExprPtr Parser::unary()
    {
        if (optional<Token> op = consume('!', '+', '-', TokenType::Not))
            return ExpressionFactory::unary(std::move(*op), compound());
        return compound();
    }

    ExprPtr Parser::compound()
    {
        ExprPtr lhs = increment();

        if (optional<Token> op = consume("+="s, "-="s, "*="s, "/="s, "%="s, "^="s, "&="s, "|="s))
        {
            ExprPtr rhs = expression();
            return create_expression<CompoundAssignment>(std::move(lhs), std::move(*op), std::move(rhs));
        }

        return lhs;
    }

    ExprPtr Parser::increment()
    {
        optional<Token> op = consume("++"s, "--"s);
        bool prefix = op.has_value();

        ExprPtr expr = property();

        if (not op)
            op = consume("++"s, "--"s);

        if (op)
            return create_expression<IncrementOperator>(std::move(expr), std::move(op.value()), prefix);
        else
            return expr;
    }

    ExprPtr Parser::property()
    {
        ExprPtr expr = primary();
        optional<Token> next;
        while ((next = consume('[', '.')))
        {
            if (next == '[')
            {
                ExprPtr index = expression();
                expr = create_expression<IndexingOperator>(std::move(expr), std::move(index));
                match(']');
            }
            else
            {
                if (is_function_call())
                {
                    expr = method_call(std::move(expr));
                }
                else
                {
                    Token name = match(TokenType::Identifier);
                    expr = create_expression<DotOperator>(std::move(expr), std::move(name));
                }
            }
        }

        return expr;
    }

    ExprPtr Parser::primary()
    {
        if (optional<Token> literal = consume(TokenType::Bool, TokenType::Int, TokenType::Float, TokenType::String, TokenType::Filename))
        {
            return create_expression<Literal>(std::move(*literal));
        }

        if (optional<Token> token = consume(TokenType::Null))
        {
            return create_expression<NullExpression>(std::move(*token));
        }

        if (optional<Token> token = consume(TokenType::This))
        {
            return create_expression<ThisExpression>(std::move(*token));
        }

        if (consume('('))
        {
            ExprPtr expr = expression();
            match(')');
            return expr;
        }

        if (optional<Token> token = consume('|'))
        {
            in_abs_ = true;
            ExprPtr expr = expression();
            match('|');
            in_abs_ = false;
            return ExpressionFactory::absolute(std::move(expr), std::move(*token));
        }

        if (peek() == TokenType::Identifier)
        {
            if (is_function_call())
            {
                return function_call();
            }

            if (peek(1) == '{')
            {
                return named_constructor();
            }

            Token name = match(TokenType::Identifier);
            return create_expression<Identifier>(std::move(name));
        }

        if (peek() == '{')
        {
            return unnamed_constructor();
        }

        if (peek() == TokenType::If)
        {
            return if_expression();
        }

        if (peek() == TokenType::Switch)
        {
            return is_switch_expression() ? switch_expression() : function_call();
        }

        if (peek() == TokenType::Default)
        {
            return default_expression();
        }

        if (peek() == TokenType::Geomprop)
        {
            return default_geom_prop_expression();
        }

        if (peek() == TokenType::Typeof)
        {
            return typeof_operator();
        }

        if (peek() == TokenType::Node)
        {
            return node_expression();
        }

        throw syntax_error(peek(), "Unexpected token: " + peek().lexeme() + ".");
    }

    ExprPtr Parser::if_expression(ExprPtr else_expr)
    {
        Token token = match(TokenType::If);
        match('(');
        ExprPtr cond_expr = expression();
        match(')');
        match('{');
        ExprPtr then_expr = expression();
        match('}');
        if (consume(TokenType::Else))
        {
            if (peek() == TokenType::If)
            {
                else_expr = if_expression(else_expr);
            }
            else
            {
                match('{');
                else_expr = expression();
                match('}');
            }
        }

        if (else_expr == nullptr)
            throw syntax_error(peek(), "Missing else branch in if-expression.");

        return create_expression<IfExpression>(std::move(cond_expr), std::move(then_expr), std::move(else_expr), std::move(token));
    }

    ExprPtr Parser::switch_expression()
    {
        Token token = match(TokenType::Switch);
        match('(');
        ExprPtr which_expr = expression();
        match(')');

        vector<SwitchCase> cases = list<SwitchCase>('{', '}', [this](const size_t){ return switch_case(); });
        if (cases.empty())
            throw syntax_error(token, "Switch expression has no cases.");

        return create_expression<SwitchExpression>(std::move(which_expr), std::move(cases), std::move(token));
    }

    ExprPtr Parser::default_expression()
    {
        Token token = match(TokenType::Default);

        TypePtr type_ = nullptr;
        if (consume('('))
        {
            type_ = type();
            match(')');
        }
        return create_expression<DefaultExpression>(std::move(type_), std::move(token));
    }

    ExprPtr Parser::default_geom_prop_expression()
    {
        Token token = match(TokenType::Geomprop);

        match('(');
        Token name_token = match(TokenType::Identifier, TokenType::String);
        string name = name_token.type() == TokenType::Identifier ? name_token.lexeme() : name_token.literal<string>();
        match(')');

        return create_expression<DefaultGeomPropExpression>(std::move(name), std::move(token));
    }

    ExprPtr Parser::function_call()
    {
        // allows switch std lib function to be called even though switch is a keyword
        Token name = match(TokenType::Identifier, TokenType::Switch);
        TypePtr template_type = nullptr;
        if (consume('<'))
        {
            template_type = type();
            match('>');
        }
        optional<ArgumentList> args = optional_list<Argument, ArgumentList>('(', ')', [this](const size_t i){ return argument(i); });
        return create_expression<FunctionCall>(string{name.lexeme()}, std::move(template_type), std::move(args), std::move(name));
    }

    ExprPtr Parser::method_call(ExprPtr instance)
    {
        Token name = match(TokenType::Identifier);
        TypePtr template_type = nullptr;
        if (consume('<'))
        {
            template_type = type();
            match('>');
        }
        optional<ArgumentList> args = optional_list<Argument, ArgumentList>('(', ')', [this](const size_t i){ return argument(i); });
        return create_expression<MethodCall>(std::move(instance), string{name.lexeme()}, std::move(template_type), std::move(args), std::move(name));
    }

    ExprPtr Parser::named_constructor()
    {
        Token type_name = match(TokenType::Identifier);
        vector<Argument> arguments = list<Argument>('{', '}', [this](const size_t i) { return argument(i); });
        return create_expression<NamedConstructor>(string{type_name.lexeme()}, std::move(arguments), std::move(type_name));
    }

    ExprPtr Parser::unnamed_constructor()
    {
        const Token token = peek();
        vector<ExprPtr> exprs = list<ExprPtr>('{', '}', [this](const size_t) { return expression(); });
        return create_expression<UnnamedConstructor>(std::move(exprs), token);
    }

    ExprPtr Parser::variable_definition_argument(ModifierList mods)
    {
        TypePtr type_ = type();
        Token name = match(TokenType::Identifier);
        return create_expression<VariableDefinitionExpression>(std::move(mods), std::move(type_), string{name.lexeme()}, std::move(name));
    }

    ExprPtr Parser::typeof_operator()
    {
        Token token = match(TokenType::Typeof);
        match('(');
        ExprPtr expr = expression();
        match(')');
        return create_expression<TypeOfOperator>(std::move(expr), std::move(token));
    }

    ExprPtr Parser::node_expression()
    {
        Token token = match(TokenType::Node);

        vector<Token> name_tokens;
        while (true)
        {
            const Token& name_token = peek();
            if (name_token == TokenType::Identifier or name_token.type().is_keyword() or name_token == TokenType::Colon)
                name_tokens.push_back(consume());
            else
                break;
        }

        if (name_tokens.empty())
            throw syntax_error(token, "Node expression is missing a name.");

        string name = Stringable::join(name_tokens);

        TypePtr template_type = nullptr;
        if (consume('<'))
        {
            template_type = type();
            match('>');
        }

        const optional<ArgumentList> args = optional_list<Argument, ArgumentList>('(', ')', [this](const size_t i){ return argument(i); });

        return create_expression<NodeExpression>(name, std::move(template_type), args.value_or(ArgumentList{}), std::move(token));
    }

    Argument Parser::argument(const size_t i)
    {
        AttributeList attrs = attributes();

        string name;
        if (peek(1) == '=')
        {
            // Must check for default and geomprop here because the image/geomprop nodes have inputs with the same name
            name = match(TokenType::Identifier, TokenType::Default, TokenType::Geomprop).lexeme();
            match('=');
        }

        const ModifierList mods = argument_modifiers();

        ExprPtr expr;
        if (is_typed_definition())
        {
            mods.validate(TokenType::Const, TokenType::Mutable, TokenType::Out);
            expr = variable_definition_argument(mods.without(TokenType::Out));
        }
        else
        {
            mods.validate(TokenType::Ref, TokenType::Out, TokenType::Uniform);
            expr = expression();
        }

        return Argument{std::move(attrs), mods.only(TokenType::Ref, TokenType::Out, TokenType::Uniform), std::move(name), std::move(expr), i};
    }

    SwitchCase Parser::switch_case()
    {
        if (peek() == TokenType::Default and peek(1) == ':')
        {
            match(TokenType::Default);
            match(':');
            return SwitchCase{/*is_default*/true, expression()};
        }

        if (const optional<Token> case_token = consume(TokenType::Case))
        {
            vector<Token> predicate = consume_until(TokenType::Colon);
            if (predicate.empty())
                throw syntax_error(*case_token, "Missing switch case predicate.");

            match(':');
            return SwitchCase{std::move(predicate), expression()};
        }

        return SwitchCase{expression()};
    }

    bool Parser::is_typed_definition() const
    {
        // consume modifiers before calling this function

        size_t i;

        if (peek() == TokenType::Identifier)
        {
            i = 1;
        }
        else if (peek(0) == '{')
        {
            static const vector<TokenType> valid_tokens = {
                TokenType::Const, TokenType::Mutable, TokenType::Uniform,
                TokenType::Identifier, '<', '>', '[', TokenType::Int, ']', ','
            };

            i = 1;
            size_t count = 1;
            while (count > 0)
            {
                Token token = peek(i);
                if (token == '{')
                    count++;
                else if (token == '}')
                    count--;
                else if (not contains(valid_tokens, token))
                    return false;
                i++;
            }
        }
        else
        {
            return false;
        }

        if (peek(i) == '[')
        {
            if (peek(i + 1) == ']')
                i += 2;
            else if (peek(i + 1) == TokenType::Int and peek(i + 2) == ']')
                i += 3;
            else
                return false;
        }

        return peek(i) == TokenType::Identifier;
    }

    bool Parser::is_function_call() const
    {
        const bool is_func_call =
            peek(0) == TokenType::Identifier and
            peek(1) == '(';

        const bool is_templated_func_call =
            peek(0) == TokenType::Identifier and
            peek(1) == '<' and
            peek(2) == TokenType::Identifier and
            peek(3) == '>' and
            peek(4) == '(';

        const bool is_templated_paramless_func_call =
            peek(0) == TokenType::Identifier and
            peek(1) == '<' and
            peek(2) == TokenType::Identifier and
            peek(3) == '>';

        return is_func_call or is_templated_paramless_func_call or is_templated_func_call;
    }

    bool Parser::is_switch_expression() const
    {
        // switch expressions are followed by their cases, e.g., switch(i) { a, b }, unlike calls to the switch node
        if (peek(0) != TokenType::Switch or peek(1) != '(')
            return false;

        size_t i = 2;
        size_t count = 1;
        while (count > 0)
        {
            if (peek(i) == '(')
                count++;
            else if (peek(i) == ')')
                count--;
            i++;
        }

        return peek(i) == '{';
    }

    bool Parser::is_constructor_definition() const
    {
        return (peek(0) == TokenType::Identifier and peek(1) == '(') or
               (peek(0) == TokenType::Inline and peek(1) == TokenType::Identifier and peek(2) == '(');
    }
}
