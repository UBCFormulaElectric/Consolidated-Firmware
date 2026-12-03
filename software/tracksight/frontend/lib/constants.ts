const PUBLIC_API_BASE_URL = process.env.NEXT_PUBLIC_API_BASE_URL || "http://localhost:5000";
const MAX_RECONECTION_ATTEMPTS = +(process.env.NEXT_PUBLIC_MAX_RECONNECTION_ATTEMPTS || 5);
const RECONNECT_INTERVAL_MS = +(process.env.NEXT_PUBLIC_RECONNECT_INTERVAL_MS || 3000);

const PRIVATE_API_BASE_URL = process.env.API_BASE_URL || "http://localhost:5000";

const API_BASE_URL = typeof window !== "undefined" ? PUBLIC_API_BASE_URL : PRIVATE_API_BASE_URL;

const IS_MOCK = process.env.NEXT_PUBLIC_USE_MOCK_DATA === "true";
const IS_DEBUG = process.env.NEXT_PUBLIC_IS_DEBUG === "true";

export {
    API_BASE_URL,
}

// Constants that are accesible from both the frontend and backend code.
export {
    PUBLIC_API_BASE_URL,
    IS_DEBUG,
    IS_MOCK,
    RECONNECT_INTERVAL_MS,
    MAX_RECONECTION_ATTEMPTS,
};

// Constants that are only accessible to the backend code.
export {
    PRIVATE_API_BASE_URL,
};

export const DRAGGABLE_TYPES = {
    WIDGET: "widget",
    SIGNAL: "signal",
} as const;

export const ENUM_COLORS = ["#FF3B2F", "#FFCC02", "#FF9500", "#35C759", "#007AFF", "#5856D6", "#AF52DE", "#FF2D55"];

export const ALERT_COLOR = "#0a5efa";
