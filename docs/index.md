# Сборка unuran-sampling

Из корня checkout выполните `bazel test //...`. Bazelisk выбирает Bazel по `.bazelversion`. Версии зависимостей объявлены в `MODULE.bazel`, результаты разрешения модулей фиксируются в lockfile. Для CI используется `--lockfile_mode=error`.

| Команда | Результат |
|---|---|
| `bazel build --config=opt //...` | Оптимизированная сборка |
| `bazel test --config=dbg //...` | Сборка с отладочной информацией и тесты |
| `bazel test --config=asan //...` | AddressSanitizer, аналогично доступны ubsan и tsan на LLVM |
| `bazel coverage --instrumentation_filter=//tests --instrument_test_targets //tests/legacy_comparison:unuran-sampling-legacy-comparison-test` | LCOV в `$(bazel info output_path)/_coverage/_coverage_report.dat` |
| `bazel run --config=opt //tests/benchmarks:unuran-sampling-benchmark -- --benchmark_out=/absolute/path/result.json --benchmark_out_format=json` | Сравнение sampling DGT и прямой инверсии трёхточечного распределения |
| `python3 tools/compile_commands.py` | Compilation database для clangd и clang-tidy в корне checkout |
| `uvx --from mkdocs==1.6.1 mkdocs serve` | Локальная документация |

Для VS Code с clangd откройте корень проекта после сборки и экспорта базы. В CLion откройте `compile_commands.json` как Compilation Database Project. При смене toolchain или целей пересоздайте базу. Для pre-commit установите buildifier v8.2.1 в PATH и выполните `pre-commit install`. Проверка вручную — `pre-commit run --all-files`.

## Границы сборки

Linux x86_64 использует LLVM 19.1.7 и закреплённый sysroot Debian bullseye. На macOS arm64 сборка использует закреплённый SDK 15.5 и системную runtime libc++ при запуске. Для Windows требуется MSVC с доступной C++23 standard library и Windows SDK. Для воспроизводимости между машинами фиксируйте также образ ОС и SDK. Bazel предупреждает, что sysroot передаётся как каталог и отслеживание изменений его содержимого ненадёжно. Заявлять полную герметичность или корректность incremental cache до устранения этого ограничения нельзя. Строгий action environment, отключение сети в sandbox и lockfile контролируют разные части сборки. Загрузка repository rules выполняется до запуска compile/test actions.

## Проверка численного пути

C-oracle собирается из локальных исходников UNU.RAN 1.12.0 в `3rd_party/unuran_legacy/upstream/`. Таргет `//3rd_party/unuran_legacy` виден тестовым пакетам и помечен `testonly`. Лицензия upstream сохранена в `3rd_party/unuran_legacy/upstream/COPYING`. Проверки для сравнения с оригинальным UNU.RAN лежат в `tests/legacy_comparison/`, микробенчмарки — в `tests/benchmarks/`. Оба пакета используют общий replay-код через `//tests:replay_support`. Текущий параметризованный тест подаёт заданные равномерные числа C-генератору DGT и сверяет ответы с ожидаемыми значениями. После порта DGT здесь появится сравнение C и C++ реализаций. Случаи проверяют границу накопленной вероятности, пропуск исхода с нулевой массой и расход случайных чисел. Benchmark сравнивает скорость C-генератора и прямой C++-инверсии на одном потоке. Порт DGT предусмотрен в CR-5.
