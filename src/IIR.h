#ifndef IIR_H
#define IIR_H

class IIR {
  public:
    IIR(float e = 0);
    void e(float v);
    float e() const;
    void reset();

    float operator=(float y);
    void assign(float y);

    operator float() const;

  private:
    float _e, _y = 0;
    bool _first = true;
};

#endif
