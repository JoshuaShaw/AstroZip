# Source conventions

Indent with four spaces. Do not use tabs. Attach opening braces to the end of the declaration or control statement.

Use snake_case for source filenames, variables, parameters, functions and methods.
Put each project-owned C++ class or struct definition in its own header.
Use two empty lines between functions or methods and between global sections.
Use one empty line between logical sections inside a function.

Use UPPER_SNAKE_CASE for named constants and lookup tables.
Prefix project-owned global variables with g_.
Explain each constant and global variable with a comment.
Put a purpose comment before every project-owned named function or method.

Keep external API names, system fields, language-defined entry points, constructor/destructor names and mandatory tool configuration filenames unchanged.
Read-only references and function parameters are variables and keep snake_case names.
Type names retain their existing PascalCase names.

.clang-format supplies indentation, attached braces and preservation of two empty lines.
.clang-tidy records naming rules, and .editorconfig records general whitespace.
Source audits and functional tests complement formatters; formatting tools alone do not validate every convention.

Keep byte counts, offsets and allocation sizes in integer types. Validate bounds before narrowing integer conversions. Do not add casts solely to silence warnings. Explicit floating-point conversion is allowed for approximate display metrics, with a comment explaining the precision boundary.
