# dx_demo Aging Test

An automated aging test suite for the dx_demo platform that runs YOLO multi-workload tests with continuous NPU monitoring for extended periods (48 hours by default).

## Overview

The aging test validates system stability by:
- Running the `yolo_multi` demo continuously for a configurable duration
- Monitoring NPU utilization and temperature in real-time
- Detecting abnormal bounding box counts (bbox errors)
- Generating detailed HTML reports with test results and logs

## Features

- ✅ Long-duration stability testing (default: 48 hours)
- ✅ Automatic NPU utilization and temperature monitoring
- ✅ Real-time process health checking
- ✅ Bbox anomaly detection
- ✅ Comprehensive HTML report generation
- ✅ Headless mode support for CI/CD
- ✅ Graceful signal handling (SIGINT, SIGTERM)

## Prerequisites

### Required Components

1. **dx_demo** - Must be built and installed in the project
2. **run_multi_demo.sh** - Located at `test/internal/run_multi_demo.sh`
3. **npu_usage** - Built NPU monitoring tool at `npu_usage/build/npu_usage`

### System Requirements

- Python 3.6+
- NPU-enabled hardware
- Sufficient disk space for 48-hour logs

## Installation

No installation required. The script is standalone and uses only Python standard library.

```bash
# Navigate to the test directory
cd /path/to/dx_demo/test/internal/aging_test

# Ensure the script is executable
chmod +x aging_test.py
```

## Usage

### Basic Usage

Run the test with display output:

```bash
./aging_test.py
```

### Headless Mode

Run without display output (recommended for CI/CD or remote execution):

```bash
./aging_test.py --no-display
```

### Command-line Options

| Option | Description |
|--------|-------------|
| `--no-display` | Run in headless mode (no display output) |
| `-h, --help` | Show help message and exit |

## Configuration

Edit the constants at the top of `aging_test.py` to customize behavior:

```python
TEST_DURATION_SECONDS = 48 * 3600  # Test duration (default: 48 hours)
RUN_MULTI_DEMO_SCRIPT = ...        # Path to run_multi_demo.sh
NPU_USAGE_PATH = ...               # Path to npu_usage binary
REPORT_DIR = ...                   # Output directory for reports
```

## Output

### Console Output

The script provides real-time status updates every 5 minutes:

```
[2026-02-10 14:30:00] dx_demo Aging Test Started
[2026-02-10 14:30:00] Duration: 43200 seconds
[2026-02-10 14:30:01] Starting: run_multi_demo.sh
[2026-02-10 14:30:03] run_multi_demo.sh started (PID: 12345)
[2026-02-10 14:30:04] npu_usage started (PID: 12346)
[2026-02-10 14:35:00] Status: Running | Elapsed: 0:05:00 | Remaining: 11:55:00
```

### HTML Reports

Reports are automatically generated in `npu_usage/reports/` directory:

- **Filename format**: `aging_test_YYYYMMDD_HHMMSS.html`
- **Location**: `test/internal/aging_test/npu_usage/reports/`

#### Report Contents

- **Status Banner**: PASSED/FAILED with color coding
- **Summary Section**: 
  - Start/End timestamps
  - Test duration
  - Process exit codes
- **Event Log**: Chronological test events with error highlighting
- **Process Outputs**: Last 100 lines of yolo_multi and npu_usage output

## Exit Codes

| Code | Description |
|------|-------------|
| `0` | Test passed successfully |
| `1` | Test failed (process error, NPU issue, or bbox anomaly) |

## Failure Conditions

The test fails if any of the following occur:

1. **Process Exit**: `yolo_multi` or `npu_usage` terminates unexpectedly
2. **NPU Utilization**: NPU usage is 0% for 10+ consecutive seconds
3. **Temperature**: NPU temperature ≥ 90°C for 10+ consecutive seconds
4. **Bbox Anomaly**: `[BBOX_ERROR]` detected in yolo output
5. **Startup Failure**: Unable to start required processes

## Monitoring

### NPU Utilization

The `npu_usage` tool monitors NPU performance in real-time:

```bash
# The script runs this automatically:
npu_usage -c
```

Exit codes:
- `0`: Normal operation
- `2`: NPU utilization was 0% for 10+ seconds
- `3`: Temperature ≥ 90°C for 10+ seconds

### Process Health

Health checks run every second:
- Process alive/dead status
- Standard output parsing for errors
- Bbox count validation

## Graceful Shutdown

The test handles interruption gracefully:

```bash
# Press Ctrl+C or send SIGTERM
kill -TERM <pid>
```

Actions on shutdown:
1. Stop monitoring processes
2. Kill yolo_multi workload
3. Capture final outputs
4. Generate HTML report
5. Exit with appropriate code

## Troubleshooting

### Test Fails to Start

**Problem**: `run_multi_demo.sh not found`

```bash
# Verify the path
ls -la ../run_multi_demo.sh
```

**Problem**: `npu_usage not found`

```bash
# Build npu_usage
cd npu_usage
mkdir -p build && cd build
cmake .. && make
```

### NPU Utilization Shows 0%

1. Check if NPU drivers are loaded
2. Verify yolo_multi is actually using the NPU
3. Check system resource availability

### Test Completes Too Quickly

- Verify `TEST_DURATION_SECONDS` configuration
- Check if processes are terminating early
- Review event log in HTML report

### High Temperature Warnings

- Ensure adequate cooling
- Check ambient temperature
- Consider reducing workload intensity

## Development

### Adding Custom Checks

Extend the `check_processes()` method:

```python
def check_processes(self) -> tuple[bool, str]:
    # Add your custom validation here
    if custom_condition:
        return False, "Custom error message"
    return True, ""
```

### Modifying Report Format

Edit the `generate_report()` method to customize HTML output.

## Project Structure

```
aging_test/
├── aging_test.py          # Main test script
├── README.md              # This file
└── npu_usage/
    ├── build/
    │   └── npu_usage      # NPU monitoring binary
    └── reports/           # Generated HTML reports
```

## License

This testing suite is part of the dx_demo project. Refer to the project's main LICENSE file.

## Support

For issues or questions:
1. Check the HTML report for detailed error information
2. Review the event log for failure patterns
3. Examine yolo_multi and npu_usage outputs in the report
