#!/bin/sh
# The wake-word skill's check (WAKE_WORD §7.4): no model in the skill — "Hey Sticky" is the person's, kept in
# components/wake_word/pack/, never in the skill's folder.
#
#   sh .agents/skills/wake-word/scripts/checks.sh
set -eu
SKILL=$(cd "$(dirname "$0")/.." && pwd)
# A model is weights: a tflite, onnx or binary file, or a pack/ folder.
found=$(find "$SKILL" \( -name '*.tflite' -o -name '*.onnx' -o -name '*.bin' -o -name '*.pb' -o -type d -name pack \) \
    -print)
if [ -n "$found" ]; then
    echo "checks: a model in the skill — keep it in components/wake_word/pack/, out of the skill:"
    echo "$found"
    exit 1
fi
echo "checks: no model in the wake-word skill"
