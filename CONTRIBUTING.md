# Contributing to Audio Toolkit

Start with the [roadmap](ROADMAP.md) and the
[issue tracker](https://github.com/hidekimaesaka/audio-toolkit/issues).
A good first contribution is to explain one unfamiliar audio term with a
small example. No video or audio equipment is required.

See the [repository layout](docs/repository-layout.md) to find where a
change belongs.

New contributors may find the [audio basics glossary](docs/audio-basics.md)
helpful.

## Pick a task

1. Check for an existing issue, assigned or linked pull request. Comment
   with your approach and ask about unresolved dependencies.
2. Fork the repository and create a branch from `main`.
3. Keep the change focused on the acceptance criteria. For a design issue,
   submit a document with a use case, options, trade-offs, a recommendation
   and unresolved questions. Show what happens when an operation fails.
4. Run the checks below and inspect the staged diff for personal
   information, credentials, local paths and generated files.
5. Open a pull request against `main`. Link the issue, explain what you
   verified and tell reviewers where you need feedback.

## Current checks

After staging your changes, run these commands from the repository root
with Python 3 and Git installed.

```
git diff --cached --check
python3 .github/check_docs.py
```

The script checks required documents and local inline links in tracked
Markdown files. Preview diagrams on GitHub and open external links manually.
There are no native build or test commands yet.

## Community and licensing

Write public contributions in English. Use examples that you have
permission to share. By contributing, you agree to license your original
contributions under [0BSD](LICENSE). Identify any third-party material and
its terms.

Follow the [code of conduct](CODE_OF_CONDUCT.md). Report vulnerabilities
through the [security policy](SECURITY.md).
