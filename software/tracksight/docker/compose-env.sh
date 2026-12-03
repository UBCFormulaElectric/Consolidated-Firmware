ENVS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../envs" && pwd)"
REQUIRED_ENV_FILES=(docker influx backend frontend)

if [ -z "$1" ]; then
    echo "Missing YAML configuration file for Docker compose, pick one from ./configs or configure your own."
    exit 1
fi

missing_env_files=()
for env_name in "${REQUIRED_ENV_FILES[@]}"; do
    if ! [ -f "$ENVS_DIR/$env_name.env" ]; then
        missing_env_files+=("$env_name")
    fi
done

if [ ${#missing_env_files[@]} -ne 0 ]; then
    echo "Missing env files in $ENVS_DIR, create them from their templates and fill them in:"
    for env_name in "${missing_env_files[@]}"; do
        echo "  cp \"$ENVS_DIR/$env_name.template.env\" \"$ENVS_DIR/$env_name.env\""
    done
    exit 1
fi

set -a
source "$ENVS_DIR/docker.env"
source "$ENVS_DIR/influx.env"
source "$ENVS_DIR/backend.env"
set +a

if [ -n "$CONTAINER_RUNTIME" ]; then :
elif command -v podman &> /dev/null; then
    CONTAINER_RUNTIME=podman
elif command -v docker &> /dev/null; then
    CONTAINER_RUNTIME=docker
else
    echo "No container runtime found. Please install Docker or Podman."
    exit 1
fi
