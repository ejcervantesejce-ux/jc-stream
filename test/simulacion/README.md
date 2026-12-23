# Simulación de un culto

Prueba todo el ecosistema de principio a fin, sin tocar cuentas reales:

- **Computadora B (transmisión):** un Windows de GitHub Actions con el instalador de JC Hub y el JC Stream compilado.
- **Computadora A (letras):** un Linux dentro de WSL, con su propia dirección de red, JC Hub y JC Lyrics.
- **Cámara:** un iPhone simulado que manda video de 2560x1440 (2K) por la red, como Blackmagic Camera. También hay una
  cámara virtual de Windows, para comprobar que JC Stream la ofrece.
- **Plataformas:** servidores RTMP de prueba (ffmpeg) que graban lo que recibirían Facebook, Instagram y TikTok.

`culto.py` maneja las ventanas como lo haría una persona, corta la red a la mitad y deja las capturas y las
grabaciones; `informe.py` las revisa. En `versiones.env` se eligen las compilaciones que se prueban.
