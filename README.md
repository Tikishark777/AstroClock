# Astro Clock

Mission control on your desk. Two round screens show the time, the satellites over your head, the next pass you can see, the Sun, Moon and planets, plus the weather, a stargazing score, meteor showers, an aurora watch, constellations and the Sun's day.

It runs on an ESP32 with two round 1.28 inch displays, and you set it up from your phone. There is no app to install and no account to create.

**Version 1.0** · **[Install it from your browser](https://tikishark777.github.io/AstroClock/)**

## What it shows

| View | Left screen | Right screen |
| --- | --- | --- |
| Sky radar | Height, speed and distance of the highest satellite | You at the centre, satellites crossing your sky |
| Next visible pass | Countdown, start time, height and cloud cover | The path across the sky and where to look |
| The Moon | Phase, percent lit, rise and set, next new or full moon | A large Moon |
| Planets | Planets above your horizon now | The planets around the Sun |
| The Sun | Rise, set, length of daylight and distance | An animated Sun |
| Planet close-up | Distance, light time, rise and set | Mercury, Venus, Mars, Jupiter or Saturn |
| Weather | Feels like, wind, humidity and three days | Animated weather and temperature |
| Stargazing score | Best hour, cloud, Moon, dark hours and planets | A score out of 100 for tonight |
| Meteor showers | Peak date, rate, Moon and when to look | Where the meteors come from |
| Aurora watch | Tonight's Kp, what you need and the next 24 hours | Northern or southern lights |
| Constellations | Which way to face, height and brightest star | A constellation that is well up, now or after dark |
| Solar Horizon | Countdown, sunrise, golden hour, sunset and full dark | The Sun's path through your day |

Pick one view or let them rotate. The left screen can stay a space clock instead.

It follows the Space Station, Tiangong, Hubble, Envisat, Terra and Landsat 9, plus one satellite of your choice. When one you could see is overhead, the right screen flashes **LOOK UP!**

## Themes

| Theme | Look |
| --- | --- |
| Deep Space | Stars on midnight blue |
| Deep Space HUD | A spacecraft instrument display |
| Celestial Atlas | Midnight blue and gold with serif lettering |
| Star Chart | An inked chart on cream |
| Modern Minimalist | Clean lines and black space |
| 1960s Space Program | A cream and orange instrument panel |
| Solar Horizon | Sky colors that follow your sunrise and sunset |
| Apollo Guidance Computer | The astronauts' display, with VERB, NOUN and three registers |

With amber or night red turned on, the two cream themes switch to Deep Space.

Venus and Mercury show their real phase and Saturn its real ring tilt. Surface details are drawings, not live pictures.

### The Apollo computer

It recreates the look of the display unit. It does not run the original Apollo software. The left screen is the computer: the time, then three figures matching whatever is on the right. The right screen is a spacecraft window that follows your rotation: the Moon with a landing scale, planets through a porthole, weather above the Earth, and satellites in a tracking sight. If the left screen is set to always show the clock, it shows VERB 16 NOUN 36 (hours, minutes, seconds) and no figures.

The status lamps show on the left for a few seconds as each screen starts.

| Lamp | Lights when |
| --- | --- |
| UPLINK ACTY | Data is downloading |
| TEMP | It is freezing outside |
| NO ATT | Wi-Fi is not connected |
| STBY | Night mode is dimming the screens |
| PROG | Passes are still being worked out |
| ALT | A satellite you could see is overhead |
| OPR ERR | Weather or orbit data is missing |
| TRACKER | A followed satellite is above the horizon |

GIMBAL LOCK and KEY REL are there for show.

Also: full color, amber or night red, 12 or 24 hour time, night mode and screen alignment.

## About the forecasts

- **Stargazing score** is Astro Clock's own estimate from the cloud, rain and humidity forecast and the Moon. It does not know about city lights.
- **Meteor rates** are the best case under a very dark sky. Expect to see fewer.
- **Aurora watch** compares NOAA's Kp forecast with your distance from the magnetic pole. It is a rough guide, and cloud can still hide the show.

## Parts

| Part | Notes |
| --- | --- |
| [30-pin ESP32 dev board](https://www.amazon.com/dp/B0DF2YJSHN) | ESP-WROOM-32 |
| [Two GC9A01 round 1.28" displays](https://www.amazon.com/dp/B0B7TFRNN1) | 240 x 240, 7 pin |
| [30-pin ESP32 GPIO breakout board](https://www.amazon.com/dp/B0BNQ85GF3) | Screw terminals, so no soldering. Needed for the [TikiShark case](https://makerworld.com/en/models/3955491-esp32-dual-display-desk-clock-swappable-faceplate) |
| Jumper wires or soldered leads | To connect the displays |
| USB cable | It has to carry data, not just power |

## Wiring

| Display pin | Left (clock) | Right (sky) |
| --- | --- | --- |
| GND | GND | GND |
| VCC | 3.3V | 3.3V |
| SCL | GPIO 18 | GPIO 18 (shared) |
| SDA | GPIO 23 | GPIO 23 (shared) |
| RES | GPIO 21 | GPIO 4 |
| DC | GPIO 17 (TX2) | GPIO 2 |
| CS | GPIO 16 (RX2) | GPIO 5 |

## Setting it up

1. Open the [install page](https://tikishark777.github.io/AstroClock/) in Chrome or Edge on a computer, plug in the ESP32 and press the install button.
2. The right screen shows a password. On your phone, join the Wi-Fi network **AstroClock-Setup** with it.
3. Go to `http://192.168.4.1` if the setup page does not open by itself.
4. On the Wi-Fi tab, choose your home network (2.4 GHz only) and enter its password.
5. Back on your home Wi-Fi, open the address the clock shows, or try `http://astroclock.local`.
6. On the Location tab, search for your address or town and press Save. What you search is sent to OpenStreetMap.

The first pass prediction can take a few minutes.

## Updating

Run the install page again. If it asks about erasing the device, leave the box unchecked to keep your settings.

## Known issue

Some screens can blink slightly while animating, most visibly on the Star Chart and 1960s Space Program themes. Turning **Animation** off on the Screens tab makes the screens redraw much less often.

## Good to know

- Pass times are predictions. The Space Station sometimes changes its orbit.
- Orbit data is fetched about twice a day, within CelesTrak's usage policy, and kept through restarts. Data older than 14 days is not used.
- Forgot the page password? Hold the BOOT button for five seconds.
- Never look at the Sun to find anything near it.

## More TikiShark clocks

See [github.com/Tikishark777](https://github.com/Tikishark777) for my clocks, with many more to come.

## Data and credits

Star positions and constellation figures are from [d3-celestial](https://github.com/ofrohn/d3-celestial) by Olaf Frohn (BSD 3-Clause, see [THIRD_PARTY.md](THIRD_PARTY.md)). Orbit data from [CelesTrak](https://celestrak.org/). Satellite math by [Hopperpop's SGP4 library](https://github.com/Hopperpop/Sgp4-Library) (MIT, in `lib/Sgp4`). Sun, Moon and planets follow Paul Schlyter's published formulas. Weather from [Open-Meteo](https://open-meteo.com/), space weather from [NOAA SWPC](https://www.swpc.noaa.gov/), meteor shower figures from the [International Meteor Organization](https://www.imo.net/), place search from [OpenStreetMap](https://www.openstreetmap.org/copyright). Your location is sent to the weather and search services.

Created by John Christensen ([@Tikishark777](https://github.com/Tikishark777)), [MIT license](LICENSE). The wiring layout follows [SkyOrb by GulfCoastMaker](https://github.com/GulfCoastMaker/SkyOrb). The TikiShark clock case is my own design, [free on MakerWorld](https://makerworld.com/en/models/3955491-esp32-dual-display-desk-clock-swappable-faceplate).
