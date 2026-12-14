# Contributing

Start with [development setup](docs/DEVELOPMENT.md) and the [test report](docs/TEST_REPORT.md). Keep changes scoped, document behavior, and use synthetic packet and API fixtures. For a hardware report include the exact chip, flash size, firmware revision, scale revision, observed status and reproduction steps. Remove Wi-Fi names, Bluetooth addresses, measurements and credentials.

Run the portable tests for parsing and state changes. Build the three 4 MiB targets for firmware changes and all nine targets for release changes. Keep architecture decisions under [ADRs](docs/adr/). Use short Conventional Commit subjects such as `fix: preserve ambiguous delivery state`.

Open an issue for reproducible failures after the repository is published. Follow [SECURITY.md](SECURITY.md) for security reports.
