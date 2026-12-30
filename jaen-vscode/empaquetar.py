#!/usr/bin/env python3
import json
import os
import zipfile

os.chdir(os.path.dirname(os.path.abspath(__file__)))
datos = json.load(open("package.json", encoding="utf-8"))

MANIFIESTO = f"""<?xml version="1.0" encoding="utf-8"?>
<PackageManifest Version="2.0.0" xmlns="http://schemas.microsoft.com/developer/vsx-schema/2011">
  <Metadata>
    <Identity Language="en-US" Id="{datos['name']}" Version="{datos['version']}" Publisher="{datos['publisher']}"/>
    <DisplayName>{datos['displayName']}</DisplayName>
    <Description xml:space="preserve">{datos['description']}</Description>
    <Tags>{datos['name']},__ext_jaen</Tags>
    <Categories>{','.join(datos['categories'])}</Categories>
    <Icon>extension/{datos['icon']}</Icon>
    <Properties>
      <Property Id="Microsoft.VisualStudio.Code.Engine" Value="{datos['engines']['vscode']}"/>
    </Properties>
  </Metadata>
  <Installation>
    <InstallationTarget Id="Microsoft.VisualStudio.Code"/>
  </Installation>
  <Dependencies/>
  <Assets>
    <Asset Type="Microsoft.VisualStudio.Code.Manifest" Path="extension/package.json" Addressable="true"/>
    <Asset Type="Microsoft.VisualStudio.Services.Content.Details" Path="extension/README.md" Addressable="true"/>
    <Asset Type="Microsoft.VisualStudio.Services.Icons.Default" Path="extension/{datos['icon']}" Addressable="true"/>
  </Assets>
</PackageManifest>
"""

TIPOS = """<?xml version="1.0" encoding="utf-8"?>
<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">
  <Default Extension=".json" ContentType="application/json"/>
  <Default Extension=".js" ContentType="application/javascript"/>
  <Default Extension=".md" ContentType="text/markdown"/>
  <Default Extension=".png" ContentType="image/png"/>
  <Default Extension=".svg" ContentType="image/svg+xml"/>
  <Default Extension=".vsixmanifest" ContentType="text/xml"/>
</Types>
"""

github = datos["repository"]["url"].removesuffix(".git") + "/raw/HEAD/jaen-vscode/"
readme = open("README.md", encoding="utf-8").read().replace('src="imgs/', f'src="{github}imgs/')

with zipfile.ZipFile("jaen.vsix", "w", zipfile.ZIP_DEFLATED) as z:
    z.writestr("extension.vsixmanifest", MANIFIESTO)
    z.writestr("[Content_Types].xml", TIPOS)
    z.writestr("extension/README.md", readme)
    for f in ("package.json", "extension.js", "analisis.js", "formato.js",
              "language-configuration.json",
              "syntaxes/jaen.tmLanguage.json", "iconos/jaen.png", "iconos/jaen.svg"):
        z.write(f, "extension/" + f)
print("Creado jaen.vsix")
