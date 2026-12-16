FROM nginx:alpine

COPY ./nginx.conf /etc/nginx/nginx.conf
COPY ./nginx/htpasswd.template /etc/nginx/templates/htpasswd.template
COPY ./nginx/resolver.conf.template /etc/nginx/templates/resolver.conf.template