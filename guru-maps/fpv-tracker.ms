<?xml version="1.0" encoding="UTF-8"?>
<customMapSource overlay="true">
    <name>FPV tracker</name>
    <geojson url="http://192.168.4.1/" updateInterval="0.017"/>
    <style>
        * {
            details-text: eval(tag('name'));
        }
        line {
            width: 2pt;
            color: #FFD600;
            linecap: round;
        }
        node {
            icon-image: 'poi_geojson.svg';
            icon-offset-y: 0;
            image-allow-overlap: true;
        }
    </style>
</customMapSource>
