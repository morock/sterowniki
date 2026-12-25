FROM python:3.13-alpine
ARG BUILD_VERSION=dev
ARG BUILD_ARCH=amd64
LABEL io.hass.version="${BUILD_VERSION}" io.hass.type="app" io.hass.arch="${BUILD_ARCH}"
WORKDIR /app
COPY requirements.txt ./
RUN pip install --no-cache-dir --only-binary :all: -r requirements.txt
COPY bociek_panel.py pamiec.py powiadomienia.py konto_net.py siec_modulow.py panel.html jezyk.js demo.json ./
CMD ["python", "-u", "bociek_panel.py", "--ha"]
