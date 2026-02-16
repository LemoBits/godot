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
/* This program is free software: you can redistribute it and/or modify   */
/* it under the terms of the GNU General Public License as published by   */
/* the Free Software Foundation, version 3.                               */
/*                                                                        */
/* This program is distributed in the hope that it will be useful,        */
/* but WITHOUT ANY WARRANTY; without even the implied warranty of         */
/* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU       */
/* General Public License for more details.                               */
/*                                                                        */
/* You should have received a copy of the GNU General Public License      */
/* along with this program. If not, see <https://www.gnu.org/licenses/>. */
/*                                                                        */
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
