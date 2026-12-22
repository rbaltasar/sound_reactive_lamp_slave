#if !defined SLUG_H
#define SLUG_H

#include <string>

/* Turn a name (UTF-8) into an identifier: "Lámpara 1" -> "lampara-1".
 * Spanish letters lose their accents, anything else becomes a separator */
inline std::string make_slug(const std::string& name, char separator)
{
  std::string slug;
  for(size_t i = 0; i < name.size(); i++)
  {
    unsigned char c = name[i];
    char out = 0;

    if(c >= 'A' && c <= 'Z') out = c - 'A' + 'a';
    else if((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out = c;
    /* Accented Latin letters are two bytes: 0xC3 and the letter */
    else if(c == 0xC3 && i + 1 < name.size())
    {
      unsigned char letter = (unsigned char)name[++i] | 0x20; //Lower case
      if(letter >= 0xA0 && letter <= 0xA5) out = 'a';
      else if(letter == 0xA7) out = 'c';
      else if(letter >= 0xA8 && letter <= 0xAB) out = 'e';
      else if(letter >= 0xAC && letter <= 0xAF) out = 'i';
      else if(letter == 0xB1) out = 'n';
      else if(letter >= 0xB2 && letter <= 0xB6) out = 'o';
      else if(letter >= 0xB9 && letter <= 0xBC) out = 'u';
    }

    if(out) slug += out;
    else if(!slug.empty() && slug.back() != separator) slug += separator;
  }
  while(!slug.empty() && slug.back() == separator) slug.pop_back();
  return slug.empty() ? "lamp" : slug;
}

#endif
/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
