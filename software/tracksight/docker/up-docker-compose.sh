if [ -z "$1" ]; then
    echo "Missing YAML configuration file for Docker compose, pick one from ./configs or configure your own."
    exit 1
fi

if ! [ -f "envs/common.env" ]; then
    echo "common.env does not exist! Create one with the template in ./envs."
    exit 1
fi

if [ -n "$CONTAINER_RUNTIME" ]; then :
elif command -v podman &> /dev/null; then
    CONTAINER_RUNTIME=podman
elif command -v docker &> /dev/null; then
    CONTAINER_RUNTIME=docker
else
    echo "No container runtime found. Please install Docker or Podman."
    exit 1
fi

echo "Running $CONTAINER_RUNTIME compose with $1"
$CONTAINER_RUNTIME compose --env-file envs/common.env -f $1 up --build "${@:2}"
