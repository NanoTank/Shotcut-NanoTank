#!/bin/bash
# Copyright (C) 2026 NanoTank. SPDX-License-Identifier: GPL-3.0-or-later
# Compatibility entry point; one canonical SDK/build/install for all extensions.
set -euo pipefail
cd /work
exec bash extensions/build/sdk-build.sh "$@"
