/**************************************************************************/
/*  test_encrypted_pack_directory.h                                       */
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

#pragma once

#include "core/error/error_macros.h"
#include "core/io/file_access.h"
#include "core/io/file_access_pack.h"
#include "core/io/pck_packer.h"
#include "core/object/script_language.h"
#include "core/string/ustring.h"

#include "tests/test_utils.h"

#include "thirdparty/doctest/doctest.h"

namespace TestEncryptedPackDirectory {

TEST_CASE("[Pack][Encryption] Mount encrypted directory pack") {
	Vector<uint8_t> key_bytes;
	get_script_encryption_key(key_bytes);
	CHECK_MESSAGE(key_bytes.size() == 32, "Script encryption key must be 32 bytes.");

	const String key_hex = String::hex_encode_buffer(key_bytes.ptr(), key_bytes.size());
	CHECK_MESSAGE(key_hex.length() == 64, "Script encryption key must encode to 64 hex chars.");

	const String payload_path = TestUtils::get_temp_path("pck_payload.txt");
	{
		Error err = OK;
		Ref<FileAccess> f = FileAccess::open(payload_path, FileAccess::WRITE, &err);
		REQUIRE_MESSAGE(err == OK, "Failed to create payload file for PCK test.");
		f->store_string("payload-123");
		f->close();
	}

	const String output_pck_path = TestUtils::get_temp_path("output_encrypted_dir.pck");
	{
		PCKPacker pck_packer;
		ERR_PRINT_OFF;
		CHECK_MESSAGE(pck_packer.pck_start(output_pck_path, 32, key_hex, true) == OK, "Starting encrypted-directory PCK should succeed.");
		CHECK_MESSAGE(pck_packer.add_file("payload.txt", payload_path, true) == OK, "Adding encrypted file to PCK should succeed.");
		CHECK_MESSAGE(pck_packer.flush() == OK, "Flushing encrypted-directory PCK should succeed.");
		ERR_PRINT_ON;
	}

	PackedData *pd = PackedData::get_singleton();
	REQUIRE_MESSAGE(pd != nullptr, "PackedData singleton must exist for pack tests.");

	CHECK_MESSAGE(pd->add_pack(output_pck_path, true, 0) == OK, "Mounting encrypted-directory PCK should succeed.");

	Error read_err = OK;
	Ref<FileAccess> rf = FileAccess::open("res://payload.txt", FileAccess::READ, &read_err);
	CHECK_MESSAGE(read_err == OK, "Reading file from mounted encrypted pack should succeed.");
	CHECK_MESSAGE(rf.is_valid(), "Mounted pack file handle should be valid.");
	if (rf.is_valid()) {
		CHECK_MESSAGE(rf->get_as_text() == "payload-123", "Decrypted payload must match expected content.");
	}

	pd->remove_path("res://payload.txt");
}

} // namespace TestEncryptedPackDirectory
