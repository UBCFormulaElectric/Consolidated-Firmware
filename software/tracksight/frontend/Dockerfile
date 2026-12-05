FROM node:22

ARG NEXT_PUBLIC_API_BASE_URL=/api
ENV NEXT_PUBLIC_API_BASE_URL=$NEXT_PUBLIC_API_BASE_URL

WORKDIR /frontend
COPY software/tracksight/frontend .
COPY software/tracksight/envs/frontend.env /envs/frontend.env
# This is a temporary fix, seems like we need to upgrade our dependencies
RUN npm install ----legacy-peer-deps
RUN npm run build
