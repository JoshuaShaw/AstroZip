"""Keep historical cases explicit; defaults.py exercises the new default behavior directly."""


# Preserve old fixture-retention and explicit deletion-check intent in existing regression cases.
def retaining_options(options):
    arguments = list(options)
    text = [str(value) for value in arguments]
    deleting = any(value == "--delete" or value.startswith("--delete=") for value in text)
    converting = any(value in {"-c", "-d", "--compress", "--decompress"} for value in text)
    cleaning = any(value.startswith("--clean=") for value in text)
    if converting and not deleting and "--keep" not in text:
        arguments.append("--keep")
    if (deleting or cleaning) and not any(value.startswith("--check=") for value in text):
        arguments.append("--check=normal")
    return arguments
