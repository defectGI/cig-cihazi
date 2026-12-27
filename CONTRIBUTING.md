# Katkı vermek

Depoyu herkes okuyabilir. Ana dala (`main`) giren her değişikliği depo sahibi onaylar.

1. Büyük bir şey yapacaksan önce bir [issue](https://github.com/defectGI/cig-cihazi/issues) aç, ne yapmak istediğini yaz. Küçük düzeltmede gerek yok. Yapılacaklar [açık işler](belgeler/acik-isler.md) listesinde.
2. Depoyu fork'la, kendi dalında çalış. Hangi dosyanın elle değişeceği README'deki [Değişiklik yaparken](README.md#değişiklik-yaparken) bölümünde.
3. `make denetle` temiz geçsin. `dsp.c` değiştiyse `make test` de geçsin.
4. Pull request aç: ne değişti, neden, nasıl denedin.
5. Onay gelince birleştirilir.

Gönderdiğin katkı, dokunduğun dosyanın [lisansıyla](README.md#lisans) yayımlanır.

Sürekli katkı verecekler depoya collaborator olarak eklenebilir. O zaman fork gerekmez ama değişiklik yine pull request ve onayla girer.
