#!/bin/sh
set -eu
cd "$(dirname "$0")"
if [ ! -x local/runtime/bin/python ]; then
  python3 -m venv local/runtime
fi
if ! local/runtime/bin/python -c "import flask,waitress,cv2" 2>/dev/null; then
  local/runtime/bin/python -m pip install -r requirements.txt
fi
exec local/runtime/bin/python app.py "$@"
