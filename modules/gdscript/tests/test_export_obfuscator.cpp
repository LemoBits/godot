/**************************************************************************/
/*  test_export_obfuscator.cpp                                             */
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

#include "tests/test_macros.h"

#include "../gdscript_export_obfuscator.h"
#include "../gdscript_parser.h"

namespace GDScriptTests {

TEST_CASE("[GDScript] Export obfuscator rewrites local identifiers") {
	const String source =
			"func add(value: int) -> int:\n"
			"\tvar local_total = value + 1\n"
			"\treturn local_total\n";

	const String obfuscated = GDScriptExportObfuscator::obfuscate_source(source);
	CHECK(obfuscated != source);
	CHECK(obfuscated.find("local_total") == -1);

	GDScriptParser parser;
	const Error err = parser.parse(obfuscated, "res://obfuscated_test.gd", false);
	CHECK(err == OK);
}

TEST_CASE("[GDScript] Export obfuscator keeps named argument labels") {
	const String source =
			"func run(speed: int) -> void:\n"
			"\tfoo(speed = speed)\n";

	const String obfuscated = GDScriptExportObfuscator::obfuscate_source(source);
	CHECK(obfuscated != source);
	CHECK(obfuscated.find("speed =") != -1);

	GDScriptParser parser;
	const Error err = parser.parse(obfuscated, "res://obfuscated_named_args_test.gd", false);
	CHECK(err == OK);
}

TEST_CASE("[GDScript] Export obfuscator rewrites for-loop variables") {
	const String source =
			"func sum_items(items: Array) -> int:\n"
			"\tvar total = 0\n"
			"\tfor item in items:\n"
			"\t\ttotal += item\n"
			"\treturn total\n";

	const String obfuscated = GDScriptExportObfuscator::obfuscate_source(source);
	CHECK(obfuscated != source);
	CHECK(obfuscated.find("for item in") == -1);

	GDScriptParser parser;
	const Error err = parser.parse(obfuscated, "res://obfuscated_for_loop_test.gd", false);
	CHECK(err == OK);
}

TEST_CASE("[GDScript] Export obfuscator rewrites local const identifiers") {
	const String source =
			"func answer() -> int:\n"
			"\tconst local_answer = 42\n"
			"\treturn local_answer\n";

	const String obfuscated = GDScriptExportObfuscator::obfuscate_source(source);
	CHECK(obfuscated != source);
	CHECK(obfuscated.find("local_answer") == -1);

	GDScriptParser parser;
	const Error err = parser.parse(obfuscated, "res://obfuscated_const_test.gd", false);
	CHECK(err == OK);
}

TEST_CASE("[GDScript] Export obfuscator skips nested function scopes") {
	const String source =
			"func build_lambda(base: int):\n"
			"\tvar f = func(value: int) -> int:\n"
			"\t\treturn base + value\n"
			"\treturn f\n";

	const String obfuscated = GDScriptExportObfuscator::obfuscate_source(source);
	CHECK(obfuscated == source);
}

TEST_CASE("[GDScript] Export obfuscator still rewrites other functions when one has nested func") {
	const String source =
			"func rewrite_me(value: int) -> int:\n"
			"\tvar local_total = value + 1\n"
			"\treturn local_total\n"
			"\n"
			"func keep_nested(base: int):\n"
			"\tvar f = func(value: int) -> int:\n"
			"\t\treturn base + value\n"
			"\treturn f\n";

	const String obfuscated = GDScriptExportObfuscator::obfuscate_source(source);
	CHECK(obfuscated != source);
	CHECK(obfuscated.find("func rewrite_me") != -1);
	CHECK(obfuscated.find("local_total") == -1);
	CHECK(obfuscated.find("func keep_nested") != -1);
	CHECK(obfuscated.find("return base + value") != -1);

	GDScriptParser parser;
	const Error err = parser.parse(obfuscated, "res://obfuscated_nested_scope_test.gd", false);
	CHECK(err == OK);
}

TEST_CASE("[GDScript] Export obfuscator exclude filter matching") {
	CHECK_FALSE(GDScriptExportObfuscator::should_obfuscate_path("res://scripts/player.gd", "res://scripts/*.gd"));
	CHECK_FALSE(GDScriptExportObfuscator::should_obfuscate_path("res://scripts/player.gd", "*.gd"));
	CHECK(GDScriptExportObfuscator::should_obfuscate_path("res://scripts/player.gd", "*.tscn"));
	CHECK(GDScriptExportObfuscator::should_obfuscate_path("res://scripts/player.gd", ""));
}

TEST_CASE("[GDScript] Export obfuscator filter supports semicolon and negation") {
	const String path = "res://scripts/player.gd";

	CHECK_FALSE(GDScriptExportObfuscator::should_obfuscate_path(path, "*.gd;addons/*"));
	CHECK(GDScriptExportObfuscator::should_obfuscate_path(path, "*.gd; !res://scripts/player.gd"));
	CHECK_FALSE(GDScriptExportObfuscator::should_obfuscate_path(path, "!res://scripts/player.gd;*.gd"));
}

TEST_CASE("[GDScript] Export obfuscator include and exclude filters") {
	const String path = "res://scripts/player.gd";

	CHECK(GDScriptExportObfuscator::should_obfuscate_path(path, "", ""));
	CHECK(GDScriptExportObfuscator::should_obfuscate_path(path, "*.gd", ""));
	CHECK_FALSE(GDScriptExportObfuscator::should_obfuscate_path(path, "*.tscn", ""));
	CHECK_FALSE(GDScriptExportObfuscator::should_obfuscate_path(path, "*.gd", "*.gd"));
	CHECK_FALSE(GDScriptExportObfuscator::should_obfuscate_path(path, "*.gd;!addons/*", "!res://scripts/player.gd;*.gd"));
	CHECK(GDScriptExportObfuscator::should_obfuscate_path(path, "*.gd", "*.gd;!res://scripts/player.gd"));
}

} // namespace GDScriptTests
