//
// Created by jaket on 27/05/2026.
//

#ifndef MXSLC_COMPILEOPTIONS_H
#define MXSLC_COMPILEOPTIONS_H

#include "common.h"
#include "constants.h"
#include "preprocess/Macro.h"
#include "Primitive.h"
#include "SourceRef.h"

namespace mxslc
{
    enum class FunctionBehaviour
    {
        NodeDef,
        NodeGraph,
        Inline,
        Comptime
    };

    struct CompileOptions
    {
        optional<fs::path> output_file;

        string version{DEFAULT_MTLX_VERSION};
        bool reduce_graph{true};
        bool validate_graph{true};
        bool decompile_hints{false};

        FunctionBehaviour default_function_behaviour{FunctionBehaviour::NodeDef};

        bool error_on_missing_globals{true};
        bool error_on_unused_globals{true};

    public:
        CompileOptions() = default;

        void add_search_directory(fs::path dir);
        void add_default_search_directories();
        void set_current_working_directory(fs::path dir);
        void clear_search_directories();
        vector<fs::path> search_directories() const;

        void add_include(fs::path include);
        void add_default_includes();
        void clear_includes();
        const vector<fs::path>& includes() const { return includes_; }

        void add_library(fs::path library);
        void clear_libraries();
        const vector<fs::path>& libraries() const { return libraries_; }

        // In-memory sources, keyed by the path as written in an #include or
        // #library directive. They take precedence over the file system, so a
        // caller can compile a multi-file project without staging it to disk.
        // Keys may be nested ("sub/a.mxsl"); a relative directive resolves
        // against the directory of the file that included it, as on disk.
        void add_source(string name, const string& contents);
        void set_sources(unordered_map<string, string> sources);
        void remove_source(const string& name);
        void clear_sources();
        const string& get_source(const string& name) const;
        bool has_source(const string& name) const;
        const unordered_map<string, string>& sources() const { return sources_; }

        // Resolve a directive path to an in-memory source or a file on disk.
        SourceRef resolve_source(const fs::path& path) const;

        void add_macro(Macro macro);
        void add_macro(string macro);
        void add_macro(string name, const string& body);
        void remove_macro(const string& name);
        void clear_macros();
        const Macro& get_macro(const string& name) const;
        bool has_macro(const string& name) const;
        const unordered_map<string, Macro>& macros() const { return macros_; }

        void add_global(string name, VarPtr value);
        void add_global(string name, Primitive value);
        void set_globals(unordered_map<string, VarPtr> globals);
        void set_globals(const unordered_map<string, Primitive>& globals);
        void clear_globals();
        const VarPtr& get_global(const string& name) const;
        bool has_global(const string& name) const;
        const unordered_map<string, VarPtr>& globals() const { return globals_; }

        void set_entry_function(string name) { entry_func_ = std::move(name); }
        bool has_entry_function() const { return not entry_func_.empty(); }
        const string& entry_function() const { return entry_func_;}

        void add_entry_function_argument(VarPtr value);
        void add_entry_function_argument(Primitive value);
        void set_entry_function_arguments(vector<VarPtr> args);
        void set_entry_function_arguments(const vector<Primitive>& args);
        void clear_entry_function_arguments();
        const vector<VarPtr>& entry_function_arguments() const { return entry_args_; }

        void set_debug_mode(const bool debug_mode) { debug_mode_ = debug_mode; }
        bool debug_mode() const { return debug_mode_; }

        void enable_reflection() { reflection_enabled_ = true; }
        bool reflection_enabled() const { return reflection_enabled_; }

        bool has_output_file() const { return output_file.has_value(); }

    private:
        static string normalise_source_name(const string& name);

        optional<fs::path> cwd_;
        vector<fs::path> search_dirs_;
        vector<fs::path> includes_;
        vector<fs::path> libraries_;
        unordered_map<string, string> sources_;
        unordered_map<string, Macro> macros_;
        unordered_map<string, VarPtr> globals_;
        string entry_func_;
        vector<VarPtr> entry_args_;
        bool debug_mode_{false};
        bool reflection_enabled_{false};
    };
}

#endif //MXSLC_COMPILEOPTIONS_H
