/**************************************************************************/
/*  gdscript_export_obfuscator.cpp                                        */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "gdscript_export_obfuscator.h"

#include "gdscript_tokenizer.h"

#include "core/templates/hash_map.h"
#include "core/templates/hash_set.h"
#include "core/templates/vector.h"

namespace {

struct Replacement {
	int offset = 0;
	int length = 0;
	String text;
};

struct ReplacementSort {
	_FORCE_INLINE_ bool operator()(const Replacement &p_a, const Replacement &p_b) const {
		return p_a.offset > p_b.offset;
	}
};

_FORCE_INLINE_ bool _is_significant_token(GDScriptTokenizer::Token::Type p_type) {
	return p_type != GDScriptTokenizer::Token::NEWLINE &&
			p_type != GDScriptTokenizer::Token::INDENT &&
			p_type != GDScriptTokenizer::Token::DEDENT &&
			p_type != GDScriptTokenizer::Token::TK_EOF;
}

Vector<int> _build_line_offsets(const String &p_source) {
	Vector<int> offsets;
	offsets.push_back(0);
	for (int i = 0; i < p_source.length(); i++) {
		if (p_source[i] == '\n') {
			offsets.push_back(i + 1);
		}
	}
	return offsets;
}

int _line_col_to_offset(const String &p_source, const Vector<int> &p_line_offsets, int p_line, int p_column) {
	ERR_FAIL_COND_V(p_line <= 0, 0);
	ERR_FAIL_COND_V(p_column <= 0, 0);
	ERR_FAIL_INDEX_V(p_line - 1, p_line_offsets.size(), 0);

	const int line_start = p_line_offsets[p_line - 1];
	const int line_end = p_line < p_line_offsets.size() ? p_line_offsets[p_line] - 1 : p_source.length();
	constexpr int TAB_SIZE = 4;

	int visual_column = 1;
	for (int i = line_start; i < line_end; i++) {
		if (visual_column >= p_column) {
			return i;
		}

		if (p_source[i] == '\t') {
			visual_column += TAB_SIZE - ((visual_column - 1) % TAB_SIZE);
		} else {
			visual_column++;
		}
	}

	return line_end;
}

void _add_replacement(const String &p_source, const Vector<int> &p_line_offsets, const GDScriptTokenizer::Token &p_token, const String &p_replacement, Vector<Replacement> &r_replacements) {
	if (p_token.source == p_replacement) {
		return;
	}
	const int offset = _line_col_to_offset(p_source, p_line_offsets, p_token.start_line, p_token.start_column);
	const int length = p_token.source.length();
	if (length <= 0) {
		return;
	}
	Replacement replacement;
	replacement.offset = offset;
	replacement.length = length;
	replacement.text = p_replacement;
	r_replacements.push_back(replacement);
}

bool _evaluate_filter_rules(const String &p_path, const String &p_filters, bool p_default_state, bool p_matched_state, bool p_negated_matched_state) {
	const String trimmed_path = p_path.trim_prefix("res://");
	const String normalized_filters = p_filters.replace(";", ",");
	const Vector<String> filters = normalized_filters.split(",", false);
	bool state = p_default_state;

	for (const String &raw_filter : filters) {
		String filter = raw_filter.strip_edges();
		if (filter.is_empty()) {
			continue;
		}

		bool negated = false;
		if (filter.begins_with("!")) {
			negated = true;
			filter = filter.trim_prefix("!").strip_edges();
			if (filter.is_empty()) {
				continue;
			}
		}

		if (p_path.matchn(filter) || trimmed_path.matchn(filter)) {
			state = negated ? p_negated_matched_state : p_matched_state;
		}
	}

	return state;
}

} // namespace

String GDScriptExportObfuscator::obfuscate_source(const String &p_source) {
	if (p_source.is_empty()) {
		return p_source;
	}

	GDScriptTokenizerText tokenizer;
	tokenizer.set_source_code(p_source);

	Vector<GDScriptTokenizer::Token> tokens;
	for (GDScriptTokenizer::Token token = tokenizer.scan(); token.type != GDScriptTokenizer::Token::TK_EOF; token = tokenizer.scan()) {
		tokens.push_back(token);
	}

	if (tokens.is_empty()) {
		return p_source;
	}

	Vector<int> prev_significant;
	Vector<int> next_significant;
	prev_significant.resize(tokens.size());
	next_significant.resize(tokens.size());

	int last_significant = -1;
	for (int i = 0; i < tokens.size(); i++) {
		prev_significant.write[i] = last_significant;
		if (_is_significant_token(tokens[i].type)) {
			last_significant = i;
		}
	}

	last_significant = -1;
	for (int i = tokens.size() - 1; i >= 0; i--) {
		next_significant.write[i] = last_significant;
		if (_is_significant_token(tokens[i].type)) {
			last_significant = i;
		}
	}

	const Vector<int> line_offsets = _build_line_offsets(p_source);
	Vector<Replacement> replacements;
	replacements.reserve(tokens.size());

	int indent_level = 0;
	int function_depth_indent = -1;
	int function_index = 0;
	int obfuscated_name_index = 0;

	bool pending_function_body = false;
	bool in_function_body = false;
	bool function_obfuscation_disabled = false;
	bool in_function_parameter_list = false;
	bool expect_function_name = false;
	bool expect_parameter_name = false;
	bool waiting_var_identifier = false;
	bool var_declaration_active = false;
	bool waiting_const_identifier = false;
	bool const_declaration_active = false;
	bool waiting_for_loop_identifier = false;
	int function_replacement_start = 0;
	int parameter_parenthesis_depth = 0;

	HashMap<StringName, StringName> local_renames;
	HashSet<StringName> reserved_names;

	auto clear_function_state = [&]() {
		local_renames.clear();
		reserved_names.clear();
		function_depth_indent = -1;
		in_function_body = false;
		function_obfuscation_disabled = false;
		obfuscated_name_index = 0;
		var_declaration_active = false;
		waiting_var_identifier = false;
		const_declaration_active = false;
		waiting_const_identifier = false;
		waiting_for_loop_identifier = false;
		function_replacement_start = 0;
	};

	auto declare_identifier = [&](const StringName &p_identifier) -> StringName {
		if (local_renames.has(p_identifier)) {
			return local_renames[p_identifier];
		}
		StringName obfuscated_name;
		do {
			obfuscated_name = StringName(vformat("__gdo_%d_%d", function_index, obfuscated_name_index++));
		} while (reserved_names.has(obfuscated_name));

		reserved_names.insert(obfuscated_name);
		local_renames.insert(p_identifier, obfuscated_name);
		return obfuscated_name;
	};

	for (int i = 0; i < tokens.size(); i++) {
		const GDScriptTokenizer::Token &token = tokens[i];

		if (token.type == GDScriptTokenizer::Token::INDENT) {
			indent_level++;
			if (pending_function_body && !in_function_body) {
				in_function_body = true;
				function_depth_indent = indent_level;
				pending_function_body = false;
			}
			continue;
		}

		if (token.type == GDScriptTokenizer::Token::DEDENT) {
			if (in_function_body && indent_level == function_depth_indent) {
				clear_function_state();
			}
			indent_level = MAX(0, indent_level - 1);
			continue;
		}

		if (token.type == GDScriptTokenizer::Token::FUNC) {
			// Nested `func` inside a function body creates another lexical scope
			// (for example lambdas). Current export obfuscation tracks only one
			// function scope, so disable obfuscation for this function only.
			if (in_function_body) {
				if (!function_obfuscation_disabled) {
					replacements.resize(function_replacement_start);
					local_renames.clear();
					reserved_names.clear();
					function_obfuscation_disabled = true;
				}
				var_declaration_active = false;
				waiting_var_identifier = false;
				const_declaration_active = false;
				waiting_const_identifier = false;
				waiting_for_loop_identifier = false;
				continue;
			}

			clear_function_state();
			pending_function_body = true;
			function_replacement_start = replacements.size();
			expect_function_name = true;
			in_function_parameter_list = false;
			expect_parameter_name = false;
			parameter_parenthesis_depth = 0;
			var_declaration_active = false;
			waiting_var_identifier = false;
			const_declaration_active = false;
			waiting_const_identifier = false;
			function_obfuscation_disabled = false;
			function_index++;
			continue;
		}

		if (pending_function_body && token.type == GDScriptTokenizer::Token::PARENTHESIS_OPEN && !expect_function_name && !in_function_parameter_list) {
			in_function_parameter_list = true;
			parameter_parenthesis_depth = 1;
			expect_parameter_name = true;
			continue;
		}

		if (in_function_parameter_list) {
			if (token.type == GDScriptTokenizer::Token::PARENTHESIS_OPEN) {
				parameter_parenthesis_depth++;
			} else if (token.type == GDScriptTokenizer::Token::PARENTHESIS_CLOSE) {
				parameter_parenthesis_depth--;
				if (parameter_parenthesis_depth <= 0) {
					in_function_parameter_list = false;
					expect_parameter_name = false;
				}
			} else if (parameter_parenthesis_depth == 1) {
				if (token.type == GDScriptTokenizer::Token::COMMA) {
					expect_parameter_name = true;
				} else if (token.type == GDScriptTokenizer::Token::IDENTIFIER && expect_parameter_name) {
					const StringName identifier = token.get_identifier();
					const StringName obfuscated_name = declare_identifier(identifier);
					_add_replacement(p_source, line_offsets, token, String(obfuscated_name), replacements);
					expect_parameter_name = false;
				} else if (token.type == GDScriptTokenizer::Token::EQUAL || token.type == GDScriptTokenizer::Token::COLON) {
					expect_parameter_name = false;
				}
			}
			continue;
		}

		if (expect_function_name && token.type == GDScriptTokenizer::Token::IDENTIFIER) {
			expect_function_name = false;
			continue;
		}

		if (in_function_body && !function_obfuscation_disabled && token.type == GDScriptTokenizer::Token::VAR) {
			var_declaration_active = true;
			waiting_var_identifier = true;
			continue;
		}

		if (in_function_body && !function_obfuscation_disabled && token.type == GDScriptTokenizer::Token::TK_CONST) {
			const_declaration_active = true;
			waiting_const_identifier = true;
			continue;
		}

		if (in_function_body && !function_obfuscation_disabled && token.type == GDScriptTokenizer::Token::FOR) {
			waiting_for_loop_identifier = true;
			continue;
		}

		if (in_function_body && var_declaration_active) {
			if (token.type == GDScriptTokenizer::Token::IDENTIFIER && waiting_var_identifier) {
				const StringName identifier = token.get_identifier();
				const StringName obfuscated_name = declare_identifier(identifier);
				_add_replacement(p_source, line_offsets, token, String(obfuscated_name), replacements);
				waiting_var_identifier = false;
				continue;
			}

			if (token.type == GDScriptTokenizer::Token::COMMA) {
				waiting_var_identifier = true;
			} else if (token.type == GDScriptTokenizer::Token::NEWLINE || token.type == GDScriptTokenizer::Token::SEMICOLON) {
				var_declaration_active = false;
				waiting_var_identifier = false;
			}
		}

		if (in_function_body && const_declaration_active) {
			if (token.type == GDScriptTokenizer::Token::IDENTIFIER && waiting_const_identifier) {
				const StringName identifier = token.get_identifier();
				const StringName obfuscated_name = declare_identifier(identifier);
				_add_replacement(p_source, line_offsets, token, String(obfuscated_name), replacements);
				waiting_const_identifier = false;
				continue;
			}

			if (token.type == GDScriptTokenizer::Token::COMMA) {
				waiting_const_identifier = true;
			} else if (token.type == GDScriptTokenizer::Token::NEWLINE || token.type == GDScriptTokenizer::Token::SEMICOLON) {
				const_declaration_active = false;
				waiting_const_identifier = false;
			}
		}

		if (in_function_body && waiting_for_loop_identifier) {
			if (token.type == GDScriptTokenizer::Token::IDENTIFIER) {
				const StringName identifier = token.get_identifier();
				const StringName obfuscated_name = declare_identifier(identifier);
				_add_replacement(p_source, line_offsets, token, String(obfuscated_name), replacements);
				waiting_for_loop_identifier = false;
				continue;
			}

			if (_is_significant_token(token.type)) {
				waiting_for_loop_identifier = false;
			}
		}

		if (!in_function_body || function_obfuscation_disabled || token.type != GDScriptTokenizer::Token::IDENTIFIER) {
			continue;
		}

		const StringName identifier = token.get_identifier();
		if (!local_renames.has(identifier)) {
			continue;
		}

		const int previous_significant_index = prev_significant[i];
		const int next_significant_index = next_significant[i];
		const GDScriptTokenizer::Token::Type previous_type = previous_significant_index >= 0 ? tokens[previous_significant_index].type : GDScriptTokenizer::Token::EMPTY;
		const GDScriptTokenizer::Token::Type next_type = next_significant_index >= 0 ? tokens[next_significant_index].type : GDScriptTokenizer::Token::EMPTY;

		if (previous_type == GDScriptTokenizer::Token::PERIOD || previous_type == GDScriptTokenizer::Token::DOLLAR) {
			continue;
		}

		const bool is_named_argument_label = next_type == GDScriptTokenizer::Token::EQUAL &&
				(previous_type == GDScriptTokenizer::Token::PARENTHESIS_OPEN || previous_type == GDScriptTokenizer::Token::COMMA);
		if (is_named_argument_label) {
			continue;
		}

		_add_replacement(p_source, line_offsets, token, String(local_renames[identifier]), replacements);
	}

	if (replacements.is_empty()) {
		return p_source;
	}

	replacements.sort_custom<ReplacementSort>();

	String obfuscated = p_source;
	for (const Replacement &replacement : replacements) {
		if (replacement.offset < 0 || replacement.length <= 0 || replacement.offset + replacement.length > obfuscated.length()) {
			return p_source;
		}
		obfuscated = obfuscated.substr(0, replacement.offset) + replacement.text + obfuscated.substr(replacement.offset + replacement.length);
	}

	GDScriptTokenizerText validation_tokenizer;
	validation_tokenizer.set_source_code(obfuscated);
	for (GDScriptTokenizer::Token validation_token = validation_tokenizer.scan(); validation_token.type != GDScriptTokenizer::Token::TK_EOF; validation_token = validation_tokenizer.scan()) {
		if (validation_token.type == GDScriptTokenizer::Token::ERROR) {
			return p_source;
		}
	}

	return obfuscated;
}

bool GDScriptExportObfuscator::should_obfuscate_path(const String &p_path, const String &p_exclude_filters) {
	return should_obfuscate_path(p_path, "", p_exclude_filters);
}

bool GDScriptExportObfuscator::should_obfuscate_path(const String &p_path, const String &p_include_filters, const String &p_exclude_filters) {
	bool included = true;
	if (!p_include_filters.strip_edges().is_empty()) {
		// Include list starts disabled and matching rules opt paths in.
		// Negated rules (prefixed with '!') opt paths out again.
		included = _evaluate_filter_rules(p_path, p_include_filters, false, true, false);
	}
	if (!included) {
		return false;
	}

	// Exclude list starts enabled and matching rules opt paths out.
	// Negated rules (prefixed with '!') opt paths back in.
	return _evaluate_filter_rules(p_path, p_exclude_filters, true, false, true);
}
