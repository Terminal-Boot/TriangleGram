#!/usr/bin/env bash

set -eo pipefail

for NAME in BOT_API BOT_TOKEN CHAT_ID MSG_ID CHANNEL PLATFORMS BASE \
    COUNTER COMMIT VERSION_STR KEYS_LOC UPDATE_DIR PORTABLE_DIR; do
  if [ -z "${!NAME}" ]; then
    echo "::error::$NAME is required."
    exit 1
  fi
done

SUFFIX="-canary-$COUNTER"
if [ "$CHANNEL" = "private" ]; then SUFFIX="$SUFFIX-private"; fi

update_file() {
  case "$1" in
    win64) echo "td-update-win-x64-$BASE$SUFFIX" ;;
    mac) echo "td-update-mac-x64-$BASE$SUFFIX" ;;
    armac) echo "td-update-mac-arm-$BASE$SUFFIX" ;;
    linux) echo "td-update-linux-x64-$BASE$SUFFIX" ;;
    *) echo "::error::Unknown platform '$1'." >&2; return 1 ;;
  esac
}

portable_file() {
  case "$1" in
    win64) echo "td-portable-win-x64-$VERSION_STR$SUFFIX.zip" ;;
    mac|armac) echo "td-portable-mac-$VERSION_STR$SUFFIX.zip" ;;
    linux) echo "td-portable-linux-x64-$VERSION_STR$SUFFIX.tar.xz" ;;
  esac
}

call() {
  local METHOD="$1"
  shift
  local RESPONSE
  RESPONSE=$(curl -s "$BOT_API/bot$BOT_TOKEN/$METHOD" "$@" || true)
  if ! echo "$RESPONSE" | jq -e '.ok == true' > /dev/null 2>&1; then
    local WHY
    WHY=$(echo "$RESPONSE" | jq -r '.description // empty' 2>/dev/null) || WHY=""
    echo "::error::$METHOD failed: ${WHY:-no response}" >&2
    return 1
  fi
  echo "$RESPONSE"
}

READY=false
for i in $(seq 1 30); do
  if curl -sf "$BOT_API/bot$BOT_TOKEN/getMe" | jq -e '.ok == true' > /dev/null; then
    READY=true
    break
  fi
  sleep 2
done
if [ "$READY" != "true" ]; then
  echo "::error::The local Bot API server did not come up."
  exit 1
fi

set -- $PLATFORMS
FIRST="$1"
PORTABLE="$PORTABLE_DIR/$(portable_file "$FIRST")"
for PLATFORM in $PLATFORMS; do
  FILE="$UPDATE_DIR/$(update_file "$PLATFORM")"
  if [ ! -f "$FILE" ]; then
    echo "::error::$FILE is missing, refusing to publish."
    exit 1
  fi
done
if [ ! -f "$PORTABLE" ]; then
  echo "::error::$PORTABLE is missing, refusing to publish."
  exit 1
fi

NOTE=""
if [ "$SIGNED" != "true" ]; then
  case "$FIRST" in
    win64) NOTE="UNSIGNED test build: no Authenticode signature." ;;
    mac|armac) NOTE="UNSIGNED test build: not signed or notarized." ;;
  esac
fi
CAPTION="Canary #$COUNTER · $COMMIT"
if [ -n "$NOTE" ]; then
  CAPTION=$(printf '%s\n%s' "$CAPTION" "$NOTE")
fi
LOG=$(
  set +e
  set +o pipefail
  ancestor=0
  if [ -n "$PREVIOUS" ] \
    && git cat-file -e "$PREVIOUS^{commit}" 2>/dev/null \
    && git merge-base --is-ancestor "$PREVIOUS" HEAD 2>/dev/null; then
    ancestor=1
  fi
  if [ "$ancestor" = 1 ] \
    && [ "$(git rev-parse "$PREVIOUS" 2>/dev/null)" != "$(git rev-parse HEAD 2>/dev/null)" ]; then
    git log --no-merges --pretty=format:'• %s' -n 20 "$PREVIOUS..HEAD" 2>/dev/null
  elif [ -n "$PREVIOUS" ] && [ "$ancestor" != 1 ]; then
    git log -1 --pretty=format:'• %s' 2>/dev/null
  else
    git log --no-merges --pretty=format:'• %s' -n 10 2>/dev/null
  fi
  exit 0
) || true
if [ -n "$LOG" ]; then
  CAPTION=$(printf '%s\n\n%s' "$CAPTION" "$LOG")
fi
CAPTION=${CAPTION:0:1000}

POSTS_JSON="{}"
for PLATFORM in $PLATFORMS; do
  RESPONSE=$(call sendDocument \
    -F chat_id="$CHAT_ID" \
    -F document=@"$UPDATE_DIR/$(update_file "$PLATFORM")" \
    -F caption="$CAPTION")
  POST=$(echo "$RESPONSE" | jq -e -r '.result.message_id | numbers')
  POSTS_JSON=$(echo "$POSTS_JSON" | jq --arg p "$PLATFORM" --argjson id "$POST" '. + {($p): $id}')
  echo "$PLATFORM -> post $POST"
done

call sendDocument \
  -F chat_id="$CHAT_ID" \
  -F document=@"$PORTABLE" \
  -F caption="Portable, $CAPTION" > /dev/null
echo "$FIRST portable posted."

MANIFEST_B64=$(base64 < "$KEYS_LOC/manifest.min.json" | tr -d '\n')
MANIFEST_SIG_B64=$(base64 < "$KEYS_LOC/manifest.sig" | tr -d '\n')

NEW=$(jq -n \
  --arg manifest "$MANIFEST_B64" \
  --arg manifest_sig "$MANIFEST_SIG_B64" \
  --arg commit "$COMMIT" \
  --argjson base "$BASE" \
  --argjson counter "$COUNTER" \
  --argjson posts "$POSTS_JSON" \
  "{
    format: 1,
    manifest: \$manifest,
    manifest_sig: \$manifest_sig,
    channels: {
      \"canary-$CHANNEL\": {
        base: \$base,
        counter: \$counter,
        commit: \$commit,
        posts: \$posts
      }
    }
  }")
if [ "${#NEW}" -gt 4096 ]; then
  echo "::error::The metadata message would exceed 4096 characters, prune the manifest."
  exit 1
fi
call editMessageText \
  -F chat_id="$CHAT_ID" \
  -F message_id="$MSG_ID" \
  --form-string text="$NEW" > /dev/null
echo "Metadata message $MSG_ID updated: canary-$CHANNEL $BASE #$COUNTER for $PLATFORMS."
