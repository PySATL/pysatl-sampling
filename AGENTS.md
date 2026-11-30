# Работа над unuran-sampling

Исходники библиотеки находятся в `unuran-sampling/`, тесты — в `tests/legacy_comparison/`, бенчмарки — в `tests/benchmarks/`. В `3rd_party/unuran_legacy/pysatl-unuran/` лежит закреплённый снимок PySATL/unuran. Сохраняй оригинальные исходники и лицензию снимка. Таргет C-эталона предназначен для тестов и бенчмарков.

Запускай `bazel test //...` из корня репозитория. Версия Bazel задана в `.bazelversion`, зависимости — в `MODULE.bazel` и `MODULE.bazel.lock`. Чтобы обновить базу команд для clangd и clang-tidy, запусти `python3 tools/compile_commands.py` после сборки.

Правила веток, коммитов и ревью описаны в [CONTRIBUTING.md](CONTRIBUTING.md). Проверки настроены в [GitHub Actions](.github/workflows/). Для запроса на коммит или push используй skill [commit-and-push](.agents/skills/commit-and-push/SKILL.md).
