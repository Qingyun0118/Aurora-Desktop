"""Short-lived Open-Meteo requests. No device location or daemon."""
import json
import math
from pathlib import Path
import sys
import time
from urllib.parse import urlencode
from urllib.request import Request, urlopen
from gi.repository import GLib
import desktop as d

INTERVAL = 1800
GEOCODE = 'https://geocoding-api.open-meteo.com/v1/search'
FORECAST = 'https://api.open-meteo.com/v1/forecast'
CACHE = Path(GLib.get_user_cache_dir()) / 'aurora-desktop/weather.json'


def city_path():
    return d.STATE / 'city.json'


def request(url, **params):
    req = Request(url + '?' + urlencode(params, safe=','), headers={'User-Agent': 'AuroraDesktop/2.0'})
    with urlopen(req, timeout=10) as response:
        return json.loads(response.read(512 * 1024))


def search(text):
    if not 2 <= len(text.strip()) <= 80:
        raise ValueError('请输入至少两个字符的城市名')
    results = request(GEOCODE, name=text.strip(), count=10, language='zh')
    cities = []
    for row in results.get('results', []):
        parts = dict.fromkeys(row.get(k) for k in ('name', 'admin1', 'country') if row.get(k))
        city = dict(name=row['name'], label=' · '.join(parts),
                    latitude=float(row['latitude']), longitude=float(row['longitude']))
        if -90 <= city['latitude'] <= 90 and -180 <= city['longitude'] <= 180:
            cities.append(city)
    return cities


def describe(code, day):
    if code == 0:
        return '晴', 'clear' if day else 'clear-night'
    if code in (1, 2):
        return '多云', 'few-clouds' if day else 'few-clouds-night'
    if code == 3:
        return '阴', 'overcast'
    if code in (45, 48):
        return '雾', 'fog'
    if code in (71, 73, 75, 77, 85, 86):
        return '降雪', 'snow'
    if code in (95, 96, 99):
        return '雷雨', 'storm'
    if 51 <= code <= 67 or 80 <= code <= 82:
        return '降雨', 'showers'
    return '天气未知', 'overcast'


def forecast(city):
    data = request(FORECAST, latitude=city['latitude'], longitude=city['longitude'],
                   current='temperature_2m,apparent_temperature,weather_code,is_day',
                   daily='temperature_2m_max,temperature_2m_min', timezone='auto',
                   forecast_days=1, temperature_unit='celsius')
    now, day = data['current'], data['daily']
    title, icon = describe(now['weather_code'], now['is_day'])
    fields = [now['temperature_2m'], now['apparent_temperature'],
              day['temperature_2m_max'][0], day['temperature_2m_min'][0]]
    temps = [round(x) for x in fields if math.isfinite(x)]
    if len(temps) != 4:
        raise ValueError('天气数据不完整')
    return dict(city=city, title=title, icon='weather-' + icon + '-symbolic',
                temps=temps, updated=int(time.time()))


def read(path):
    try:
        data = d.load(path)
        return data if isinstance(data, dict) else {}
    except (ValueError, OSError):
        return {}


def current(action):
    city = read(city_path())
    if not city:
        return {}
    cached = read(CACHE)
    if (cached.get('city') != city or not isinstance(cached.get('updated'), int)
            or not isinstance(cached.get('temps'), list) or len(cached['temps']) != 4):
        cached = {'city': city}
    age = time.time() - cached.get('updated', 0)
    if action == 'cached' or (action == 'check' and 0 <= age < INTERVAL):
        return cached
    try:
        result = forecast(city)
        if city == read(city_path()):
            d.save(CACHE, result)
        return result
    except (OSError, ValueError, KeyError, IndexError, TypeError, OverflowError):
        return dict(cached, offline=True)


if __name__ == '__main__':
    print(json.dumps(current(sys.argv[1]), ensure_ascii=False))
