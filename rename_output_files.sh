#!/usr/bin/env bash

set -euo pipefail

# Usage: ./rename_output_files.sh /path/to/output
output_dir="${1:-.}"

old_names=(
  mleaching
  mn_immo
  mn_mineralization
  mn_volatilization
  mn2_emis
  mn2o_denit
  mn2o_nit
  mnuptake
  mbnf
  mgpp
  mnpp
  mrh
  mevap
  mtransp
  minterc
  mrunoff
)

if [[ ! -d "$output_dir" ]]; then
  echo "Error: directory does not exist: $output_dir" >&2
  exit 1
fi

rename_file()
{
  local source_file="$1"
  local target_file="$2"

  if [[ -e "$source_file" && -e "$target_file" ]]; then
    echo "Error: source and target both exist:" >&2
    echo "  $source_file" >&2
    echo "  $target_file" >&2
    exit 1
  elif [[ -e "$source_file" ]]; then
    echo "Renaming: $source_file -> $target_file"
    mv -- "$source_file" "$target_file"
  elif [[ -e "$target_file" ]]; then
    echo "Already renamed: $target_file"
  else
    echo "Skipping missing file: $source_file"
  fi
}

for old_name in "${old_names[@]}"; do
  new_name="${old_name#m}"

  old_bin="${output_dir}/${old_name}.bin"
  new_bin="${output_dir}/${new_name}.bin"

  old_json="${output_dir}/${old_name}.bin.json"
  new_json="${output_dir}/${new_name}.bin.json"

  rename_file "$old_bin" "$new_bin"
  rename_file "$old_json" "$new_json"

  # Update all references such as "mleaching.bin" to "leaching.bin".
  if [[ -f "$new_json" ]]; then
    old_reference="${old_name}.bin"
    new_reference="${new_name}.bin"

    if grep -Fq -- "$old_reference" "$new_json"; then
      echo "Updating metadata: $old_reference -> $new_reference in $new_json"

      sed -i \
        "s|${old_name}\.bin|${new_name}.bin|g" \
        "$new_json"
    else
      echo "Metadata already updated: $new_json"
    fi

    # Verify that no obsolete reference remains.
    if grep -Fq -- "$old_reference" "$new_json"; then
      echo "Error: old reference remains in $new_json" >&2
      exit 1
    fi

    # Validate JSON syntax when jq is available.
    if command -v jq >/dev/null 2>&1; then
      jq empty "$new_json"
    fi
  fi
done
