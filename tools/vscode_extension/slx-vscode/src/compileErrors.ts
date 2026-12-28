// Works out where the errors of mxslc are.
//
// The compiler reports every error it finds in a compile, each with its
// category, its message and, when it knows them, the source and line it is in:
//
//     { category: 'Runtime error', message: 'Variable ... not defined: x.', file: 'sub/colors.mxsl', line: 4 }
//
// The file is the key of an in-memory source, see includes.ts, and is absent
// for errors in the source the compiler was given directly. Lines are 1-based.
import * as path from 'node:path';
import { ROOT_KEY, normaliseKey, type DirectiveOrigin, type IncludedSource, type SourceSet } from './includes';
import type { CompileErrorInfo } from './engineProtocol';

const MISSING_FILE_ERROR = /^File (.+?) could not be found\./;
const ANSI_ESCAPE = /\x1b\[[0-9;]*m/g;

export function stripAnsiCodes(text: string): string {
    return text.replace(ANSI_ESCAPE, '');
}

/** Returns the path in a "File X could not be found" error, if it is one. */
export function findMissingFile(message: string): string | undefined {
    return MISSING_FILE_ERROR.exec(message)?.[1];
}

const CHARACTER_OFFSET = /at character (\d+)/;

/** Returns the character offset in a MaterialX XML parse error, if it has one. */
export function findCharacterOffset(message: string): number | undefined {
    const match = CHARACTER_OFFSET.exec(message);
    return match ? Number(match[1]) : undefined;
}

/** Sums up errors in one line, e.g. for a notification: the first line of the first error and how many more there are. */
export function summariseErrors(errors: readonly CompileErrorInfo[]): string {
    const first = errors[0]?.message.split('\n')[0] ?? '';
    return errors.length > 1 ? `${first} (+${errors.length - 1} more)` : first;
}

/** A range on one line, in the document being compiled or in a file it includes. */
export interface ErrorSpan {
    /** The included file the span is in, or undefined for the document being compiled. */
    filePath: string | undefined;
    /** 0-based line. */
    line: number;
    /** 0-based start and end columns. */
    start: number;
    end: number;
}

export interface ErrorReport {
    span: ErrorSpan;
    message: string;
    /** The category of the compiler error, e.g. "Syntax error", or empty if it has none. */
    category: string;
    /** For an error reported on an #include line: where the error actually is. */
    related?: { span: ErrorSpan; message: string };
}

/** Returns the span covering a line's text, ignoring leading and trailing whitespace. */
function spanLine(filePath: string | undefined, text: string, line: number): ErrorSpan {
    const lines = text.split('\n');
    const index = Math.max(0, Math.min(line, lines.length - 1));
    const lineText = lines[index].replace(/\s+$/, '');
    const start = lineText.length - lineText.trimStart().length;
    return { filePath, line: index, start, end: lineText.length };
}

function spanDirective(origin: DirectiveOrigin): ErrorSpan {
    const { line, start, end } = origin.directive;
    return { filePath: origin.fromKey === ROOT_KEY ? undefined : origin.fromFilePath, line, start, end };
}

function findSourceByKey(sourceSet: SourceSet, key: string): IncludedSource | undefined {
    return sourceSet.sources.find((source) => source.key === key);
}

function findMissingDirective(sourceSet: SourceSet, missingPath: string): DirectiveOrigin | undefined {
    const wanted = normaliseKey(missingPath);
    return (
        sourceSet.missing.find((origin) => normaliseKey(origin.directive.target) === wanted) ??
        sourceSet.missing.find((origin) => path.posix.basename(origin.directive.target) === path.posix.basename(wanted))
    );
}

/** Follows the include chain up to the directive in the document being compiled. */
function findRootDirective(sourceSet: SourceSet, origin: DirectiveOrigin): DirectiveOrigin {
    let current = origin;
    for (let depth = 0; current.fromKey !== ROOT_KEY && depth < sourceSet.sources.length; depth++) {
        const parent = findSourceByKey(sourceSet, current.fromKey);
        if (!parent) break;
        current = parent.origin;
    }
    return current;
}

/** Reports an error in an included file on the #include line of the document being compiled. */
function reportOnRootDirective(sourceSet: SourceSet, origin: DirectiveOrigin, includedName: string, error: ErrorReport): ErrorReport {
    return {
        span: spanDirective(findRootDirective(sourceSet, origin)),
        message: `Error in included file "${includedName}": ${error.message}`,
        category: error.category,
        related: { span: error.span, message: error.message },
    };
}

/** Reports an error in an included source in that file and on the #include line of the document being compiled. */
function reportInSource(sourceSet: SourceSet, source: IncludedSource | undefined, error: ErrorReport): ErrorReport[] {
    return source ? [error, reportOnRootDirective(sourceSet, source.origin, source.key, error)] : [error];
}

/** Reports a file the compiler could not find on the directive that names it. */
function reportMissingFile(sourceSet: SourceSet, missing: DirectiveOrigin, category: string): ErrorReport[] {
    const error = {
        span: spanDirective(missing),
        message: `Cannot find "${missing.directive.target}". Files are looked for next to the file containing the directive, then in the slx.includePaths folders.`,
        category,
    };
    return reportInSource(sourceSet, findSourceByKey(sourceSet, missing.fromKey), error);
}

function locateCompileError(error: CompileErrorInfo, rootText: string, sourceSet: SourceSet): ErrorReport[] {
    const { category } = error;

    const missingPath = findMissingFile(error.message);
    const missing = missingPath !== undefined ? findMissingDirective(sourceSet, missingPath) : undefined;
    if (missing) return reportMissingFile(sourceSet, missing, category);

    const line = (error.line ?? 1) - 1;
    if (error.file === undefined) {
        return [{ span: spanLine(undefined, rootText, line), message: error.message, category }];
    }

    const source = findSourceByKey(sourceSet, normaliseKey(error.file));
    if (!source) {
        const location = error.line !== undefined ? `${error.file}:${error.line}` : error.file;
        return [{ span: spanLine(undefined, rootText, 0), message: `${location}: ${error.message}`, category }];
    }
    return reportInSource(sourceSet, source, { span: spanLine(source.filePath, source.text, line), message: error.message, category });
}

/**
 * Works out where the errors of a compile are. An error in an included file is
 * reported in that file and again on the #include line of the document being
 * compiled, so it is visible from the document.
 */
export function locateCompileErrors(errors: readonly CompileErrorInfo[], rootText: string, sourceSet: SourceSet): ErrorReport[] {
    return errors.flatMap((error) => locateCompileError(error, rootText, sourceSet));
}

/** Works out where a decompile error is in the MaterialX document. */
export function locateDecompileError(error: CompileErrorInfo, text: string): ErrorReport {
    const offset = findCharacterOffset(error.message);
    const line = offset !== undefined ? text.slice(0, offset).split('\n').length - 1 : 0;
    return { span: spanLine(undefined, text, line), message: error.message, category: error.category };
}
