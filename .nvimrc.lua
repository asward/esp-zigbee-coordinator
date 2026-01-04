return {
	lsp_servers = { "clangd" },
	lsp_configs = {
		clangd = {
			filetypes = { "c", "cpp", "objc", "objcpp" },
			cmd = {
				"clangd",
				"--background-index",
				"--clang-tidy",
				"--header-insertion=iwyu",
				"--completion-style=detailed",
				"--function-arg-placeholders",
				"--fallback-style=llvm",
			},
			init_options = {
				clangdFileStatus = true,
				usePlaceholders = true,
				completeUnimported = true,
				semanticHighlighting = true,
			},
			root_dir_patterns = {
				"compile_commands.json",
				"sdkconfig",
				"CMakeLists.txt",
				".git",
			},
		},
	},

	filetype_configs = {
		c = {
			opts = {
				tabstop = 4,
				shiftwidth = 4,
				expandtab = true,
				textwidth = 100,
			},
		},
		cpp = {
			opts = {
				tabstop = 4,
				shiftwidth = 4,
				expandtab = true,
				textwidth = 100,
			},
		},
	},
}
