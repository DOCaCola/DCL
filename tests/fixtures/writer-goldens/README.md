# Canonical writer fixtures

The inventory selects the class catalog for each form or clipboard fragment. The writer scenario checks canonical UTF-8 output byte for byte, including LF line endings and the final newline. Refusal fixtures carry their expected diagnostics.

Forms store owner-qualified names and omit default fields. Clipboard fragments keep local IDs and external references. The field encodings and ordering are documented in [Form codec](../../../docs/form-codec-usage.md).
