import { existsSync } from "node:fs";
import { fileURLToPath } from "node:url";

const FRONTEND_ENV_FILE = new URL("../envs/frontend.env", import.meta.url);

if (existsSync(FRONTEND_ENV_FILE)) {
    process.loadEnvFile(FRONTEND_ENV_FILE);
} else {
    console.warn(`${fileURLToPath(FRONTEND_ENV_FILE)} not found, using defaults. Copy it from frontend.template.env.`);
}

/** @type {import('next').NextConfig} */
const nextConfig = {
    typescript: {
        ignoreBuildErrors: true,
    },
    images: {
        unoptimized: true,
    },
};

export default nextConfig;
