def alias: "2132f42c-bb40-43d7-b17f-02780cc02132";
def key($name;$type): {name:$name,label:$name,type:$type,settings:{}};
def entry($id;$widget;$type;$title;$row;$col;$width;$height;$config):
  {id:$id,layout:{row:$row,col:$col,sizeX:$width,sizeY:$height},widget:{id:$id,typeFullFqn:("system."+$widget),type:$type,sizeX:$width,sizeY:$height,row:$row,col:$col,config:({title:$title,showTitle:true,useDashboardTimewindow:true,settings:{},actions:{}}+$config)}};
def chart($id;$title;$keys;$row;$col;$width): entry($id;"charts.basic_timeseries";"timeseries";$title;$row;$col;$width;5;{datasources:[{type:"entity",entityAliasId:alias,dataKeys:[$keys[] | key(.;"timeseries")]}]});
def rpc($id;$widget;$title;$col;$settings): entry($id;("control_widgets."+$widget);"rpc";$title;10;$col;8;4;{targetDeviceAliasIds:[alias],targetDevice:{type:"entity",entityAliasId:alias},settings:$settings});
[
chart("fb80e077-bde5-4162-9fd0-000000000001";"Temperatura y umbral (°C)";["temp","umbral"];0;0;16),
chart("fb80e077-bde5-4162-9fd0-000000000002";"Humedad (% HR)";["hum"];0;16;8),
chart("fb80e077-bde5-4162-9fd0-000000000003";"Puerta y transporte";["puerta","t_puerta_s","inclinaciones"];5;0;12),
chart("fb80e077-bde5-4162-9fd0-000000000004";"Orden, tensión y alarma";["rele","rele_fb","alarma_local","dht_ok"];5;12;12),
rpc("fb80e077-bde5-4162-9fd0-000000000005";"switch_control";"Ventilador manual";0;{getValueMethod:"getRele",setValueMethod:"setRele",requestTimeout:1000,initialValue:false}),
rpc("fb80e077-bde5-4162-9fd0-000000000006";"knob_control";"Umbral alto (°C)";8;{setValueMethod:"setUmbral",minValue:3,maxValue:40,initialValue:8,requestTimeout:1000}),
rpc("fb80e077-bde5-4162-9fd0-000000000007";"rpcbutton";"Reconocer alarma";16;{methodName:"silenciarAlarma",methodParams:"{}",buttonText:"Silenciar",oneWayElseTwoWay:false,requestTimeout:1000}),
chart("fb80e077-bde5-4162-9fd0-000000000008";"RTOS: máximos por ventana (µs)";["jitter_a_us","exec_a_us"];14;0;12),
chart("fb80e077-bde5-4162-9fd0-000000000009";"Enlace e historial";["rssi","buf_pendientes","perdidos"];14;12;12),
entry("fb80e077-bde5-4162-9fd0-000000000010";"alarm_widgets.alarms_table";"alarm";"Alarmas del nodo";19;0;24;6;{alarmSource:{type:"entity",entityAliasId:alias,dataKeys:[["createdTime","type","severity","status"][] | key(.;"alarm")]}})
] as $entries |
{title:"Cadena de frío | EBAIS",configuration:{widgets:($entries|map({key:.id,value:.widget})|from_entries),entityAliases:{(alias):{id:alias,alias:"Nodo EBAIS",filter:{type:"entityName",resolveMultiple:false,entityType:"DEVICE",entityNameFilter:"EBAIS-01"}}},states:{default:{name:"Monitor",root:true,layouts:{main:{gridSettings:{columns:24,margin:8},widgets:($entries|map({key:.id,value:.layout})|from_entries)}}}},timewindow:{realtime:{timewindowMs:600000},aggregation:{type:"NONE",limit:1000}},settings:{}}}